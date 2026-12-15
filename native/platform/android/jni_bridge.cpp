#include "android_surface_sink.hpp"
#include "opaque_handle_allocator.hpp"
#include "android_socket_adapter.hpp"
#include "claritylink/authorized_media_provider.hpp"
#if defined(CLARITYLINK_TEST_DIAGNOSTICS)
#include "r7c6_race_controller.hpp"
#endif

#include <android/native_window_jni.h>
#include <android/log.h>
#include <jni.h>
#include <memory>
#include <atomic>
#include <map>
#include <mutex>
#include <stdexcept>
#include <set>
#include <limits>
#include <unordered_map>
#include <dirent.h>
#include <cstdio>
#include <cstring>
#include <unistd.h>

namespace {
using claritylink::ReceiverGeneration;
using claritylink::StreamConfig;
using claritylink::StreamType;
using claritylink::SyntheticTestAuthenticationAuthority;
using claritylink::UnavailableAuthenticationAuthority;
using claritylink::EncodedVideoDecoder;
using claritylink::EncodedVideoDecoderFactory;
using claritylink::android::AndroidSurfaceSink;
using claritylink::android::AndroidSocketAdapter;
std::mutex registry_mutex;
claritylink::android::OpaqueHandleAllocator next_handle;
claritylink::android::OpaqueHandleTable<AndroidSurfaceSink> surfaces(next_handle);
claritylink::android::OpaqueHandleTable<ReceiverGeneration> receivers(next_handle);
std::set<jlong> lab_receivers;
std::mutex provider_mutex;
std::unordered_map<jlong, std::unique_ptr<claritylink::AuthorizedMediaProvider>> providers;
std::atomic<jlong> global_jni_refs{0};

class ScopedEnv {
 public:
  explicit ScopedEnv(JavaVM* vm) : vm_(vm) {
    if (vm_->GetEnv(reinterpret_cast<void**>(&env_), JNI_VERSION_1_6) == JNI_EDETACHED) {
      if (vm_->AttachCurrentThread(&env_, nullptr) == JNI_OK) attached_ = true;
      else env_ = nullptr;
    }
  }
  ~ScopedEnv() { if (attached_) vm_->DetachCurrentThread(); }
  JNIEnv* get() const { return env_; }
 private: JavaVM* vm_; JNIEnv* env_ = nullptr; bool attached_ = false;
};

class JniSurfaceDecoder final : public EncodedVideoDecoder {
 public:
  JniSurfaceDecoder(JavaVM* vm, JNIEnv* env, jobject decoder) : vm_(vm) {
    object_ = env->NewGlobalRef(decoder);
    if (object_) global_jni_refs.fetch_add(1);
    jclass cls = env->GetObjectClass(decoder);
    decode_ = env->GetMethodID(cls, "decode", "([BJJJ)I");
    configure_ = env->GetMethodID(cls, "configureStream", "(II[BJ)Z");
    eos_ = env->GetMethodID(cls, "signalEndOfStream", "(JJJ)I");
    close_ = env->GetMethodID(cls, "close", "()V");
    env->DeleteLocalRef(cls);
    if (!object_ || !decode_ || !configure_ || !eos_ || !close_ || env->ExceptionCheck()) {
      if (env->ExceptionCheck()) env->ExceptionClear();
      if (object_) { env->DeleteGlobalRef(object_); object_ = nullptr; global_jni_refs.fetch_sub(1); }
      throw std::runtime_error("API17 decoder method contract mismatch");
    }
  }
  ~JniSurfaceDecoder() override { close(); ScopedEnv scoped(vm_); if (scoped.get() && object_) { scoped.get()->DeleteGlobalRef(object_); global_jni_refs.fetch_sub(1); } }
  bool configure_stream(const std::vector<uint8_t>& configuration, uint32_t width,
                        uint32_t height, uint64_t stream_generation) noexcept override {
    ScopedEnv scoped(vm_); JNIEnv* env = scoped.get();
    if (!env || !object_ || configuration.empty() || configuration.size() > 65536 ||
        width > static_cast<uint32_t>(std::numeric_limits<jint>::max()) ||
        height > static_cast<uint32_t>(std::numeric_limits<jint>::max()) ||
        stream_generation == 0 || configuration.size() > static_cast<size_t>(std::numeric_limits<jsize>::max()))
      return false;
    jbyteArray array = env->NewByteArray(static_cast<jsize>(configuration.size()));
    if (!array) return false;
    env->SetByteArrayRegion(array, 0, static_cast<jsize>(configuration.size()),
        reinterpret_cast<const jbyte*>(configuration.data()));
    const jboolean result = env->ExceptionCheck() ? JNI_FALSE :
        env->CallBooleanMethod(object_, configure_, static_cast<jint>(width),
            static_cast<jint>(height), array, static_cast<jlong>(stream_generation));
    if (env->ExceptionCheck()) { env->ExceptionClear(); env->DeleteLocalRef(array); return false; }
    env->DeleteLocalRef(array);
    return result == JNI_TRUE;
  }
  int decode(const std::vector<uint8_t>& bytes, uint64_t generation, uint64_t timestamp) noexcept override {
    ScopedEnv scoped(vm_); JNIEnv* env = scoped.get(); if (!env || !object_ || bytes.empty()) return -1;
    jbyteArray array = env->NewByteArray(static_cast<jsize>(bytes.size())); if (!array) return -1;
    env->SetByteArrayRegion(array, 0, static_cast<jsize>(bytes.size()), reinterpret_cast<const jbyte*>(bytes.data()));
    jint result = -1;
    if (!env->ExceptionCheck()) result = env->CallIntMethod(object_, decode_, array,
        static_cast<jlong>(timestamp), static_cast<jlong>(generation), static_cast<jlong>(5000));
    if (env->ExceptionCheck()) { env->ExceptionClear(); result = -1; }
    env->DeleteLocalRef(array); return result;
  }
  int signal_end_of_stream(uint64_t generation, uint64_t timestamp) noexcept override {
    ScopedEnv scoped(vm_); JNIEnv* env = scoped.get(); if (!env || !object_) return -1;
    jint result = env->CallIntMethod(object_, eos_, static_cast<jlong>(timestamp),
        static_cast<jlong>(generation), static_cast<jlong>(1000));
    if (env->ExceptionCheck()) { env->ExceptionClear(); result = -1; } return result;
  }
  void close() noexcept override {
    if (closed_ || !object_) return; closed_ = true;
    ScopedEnv scoped(vm_); JNIEnv* env = scoped.get(); if (!env) return;
    env->CallVoidMethod(object_, close_); if (env->ExceptionCheck()) env->ExceptionClear();
  }
 private:
  JavaVM* vm_; jobject object_ = nullptr; jmethodID decode_ = nullptr, configure_ = nullptr,
      eos_ = nullptr, close_ = nullptr; bool closed_ = false;
};

class JniSurfaceDecoderFactory final : public EncodedVideoDecoderFactory {
 public:
  JniSurfaceDecoderFactory(JavaVM* vm, JNIEnv* env, jobject factory) : vm_(vm) {
    factory_ = env->NewGlobalRef(factory); jclass cls = env->GetObjectClass(factory);
    if (factory_) global_jni_refs.fetch_add(1);
    create_ = env->GetMethodID(cls, "create", "(IJ)Lorg/claritylink/android/Api17SurfaceH264Decoder;");
    env->DeleteLocalRef(cls);
    if (!factory_ || !create_ || env->ExceptionCheck()) {
      if (env->ExceptionCheck()) env->ExceptionClear();
      if (factory_) { env->DeleteGlobalRef(factory_); factory_ = nullptr; global_jni_refs.fetch_sub(1); }
      throw std::runtime_error("decoder factory contract mismatch");
    }
  }
  ~JniSurfaceDecoderFactory() override { ScopedEnv scoped(vm_); if (scoped.get() && factory_) { scoped.get()->DeleteGlobalRef(factory_); global_jni_refs.fetch_sub(1); } }
  std::unique_ptr<EncodedVideoDecoder> create(StreamType type, uint64_t generation) override {
    ScopedEnv scoped(vm_); JNIEnv* env = scoped.get(); if (!env) return nullptr;
    jobject decoder = env->CallObjectMethod(factory_, create_, static_cast<jint>(type), static_cast<jlong>(generation));
    if (env->ExceptionCheck() || !decoder) { if (env->ExceptionCheck()) env->ExceptionClear(); return nullptr; }
    try { auto result = std::make_unique<JniSurfaceDecoder>(vm_, env, decoder); env->DeleteLocalRef(decoder); return result; }
    catch (...) { env->DeleteLocalRef(decoder); throw; }
  }
 private: JavaVM* vm_; jobject factory_ = nullptr; jmethodID create_ = nullptr;
};

void fail(JNIEnv* env, const char* message) {
  jclass type = env->FindClass("java/lang/IllegalStateException");
  if (type) env->ThrowNew(type, message);
}
bool valid_stream(jint value) { return value == 110 || value == 111; }
}

extern "C" JNIEXPORT jlong JNICALL
Java_org_claritylink_android_NativeBridge_nativeCreateReceiverWithMediaCodecs(
    JNIEnv* env, jclass, jlong generation, jlong primary_id, jlong secondary_id,
    jobject decoder_factory, jboolean explicit_lab_mode) try {
  if (explicit_lab_mode != JNI_TRUE || generation <= 0 || primary_id <= 0 ||
      secondary_id <= 0 || !decoder_factory) {
    fail(env, "MediaCodec receiver path is restricted to explicit dual-stream lab mode"); return 0;
  }
  std::shared_ptr<AndroidSurfaceSink> primary = surfaces.get(primary_id);
  std::shared_ptr<AndroidSurfaceSink> secondary = surfaces.get(secondary_id);
  if (!primary || !secondary ||
      !primary->matches(static_cast<uint64_t>(generation), StreamType::Type110) ||
      !secondary->matches(static_cast<uint64_t>(generation), StreamType::Type111)) {
    fail(env, "MediaCodec Surface identity mismatch"); return 0;
  }
  JavaVM* vm = nullptr; if (env->GetJavaVM(&vm) != JNI_OK || !vm) { fail(env, "Java VM unavailable"); return 0; }
  auto factory = std::make_shared<JniSurfaceDecoderFactory>(vm, env, decoder_factory);
  auto authority = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto receiver = std::make_shared<ReceiverGeneration>(static_cast<uint64_t>(generation),
      primary, secondary, authority, factory);
  if (!receiver->exchange_info(static_cast<uint64_t>(generation))) { fail(env, "lab receiver start rejected"); return 0; }
  jlong id = static_cast<jlong>(receivers.insert(std::move(receiver)));
  { std::lock_guard<std::mutex> lock(registry_mutex); lab_receivers.insert(id); }
  return id;
} catch (...) { fail(env, "MediaCodec receiver creation failed"); return 0; }

extern "C" JNIEXPORT jlong JNICALL
Java_org_claritylink_android_NativeBridge_nativeAttachSurface(JNIEnv* env, jclass,
    jobject surface, jlong generation, jint stream, jlong token) try {
  if (!surface || generation <= 0 || token <= 0 || !valid_stream(stream)) {
    fail(env, "invalid surface ownership tuple"); return 0;
  }
  ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
  if (env->ExceptionCheck()) { if(window) ANativeWindow_release(window); return 0; }
  if (!window) { fail(env, "Surface has no native window"); return 0; }
  std::unique_ptr<ANativeWindow, decltype(&ANativeWindow_release)> temporary_window(window, &ANativeWindow_release);
  auto sink = std::make_shared<AndroidSurfaceSink>(window, static_cast<uint64_t>(generation),
      static_cast<StreamType>(stream), static_cast<uint64_t>(token));
  temporary_window.reset(); // sink acquired its own reference
  if (!sink->valid()) { fail(env, "surface sink initialization failed"); return 0; }
  return static_cast<jlong>(surfaces.insert(std::move(sink)));
} catch (...) { fail(env, "native surface attach failed"); return 0; }

extern "C" JNIEXPORT void JNICALL
Java_org_claritylink_android_NativeBridge_nativeReleaseSurface(JNIEnv* env, jclass, jlong id) {
  std::shared_ptr<AndroidSurfaceSink> sink;
  sink = surfaces.erase(id);
  if (!sink) { fail(env, "invalid or released surface handle"); return; }
  sink->invalidate();
}

extern "C" JNIEXPORT void JNICALL
Java_org_claritylink_android_NativeBridge_nativeClearSurface(JNIEnv* env, jclass, jlong id, jlong generation) {
  std::shared_ptr<AndroidSurfaceSink> sink;
  if (generation <= 0 || !(sink = surfaces.get(id))) {
    fail(env,"invalid surface clear request"); return;
  }
  sink->clear(static_cast<uint64_t>(generation));
}

extern "C" JNIEXPORT jlong JNICALL
Java_org_claritylink_android_NativeBridge_nativeCreateReceiver(JNIEnv* env, jclass,
    jlong generation, jlong primary_id, jlong secondary_id, jboolean lab_mode) try {
  if (generation <= 0 || primary_id <= 0) { fail(env, "receiver requires generation and primary surface"); return 0; }
  std::shared_ptr<AndroidSurfaceSink> primary, secondary;
  primary = surfaces.get(primary_id);
  if (!primary) { fail(env, "unknown primary surface handle"); return 0; }
  if (secondary_id != 0) { secondary = surfaces.get(secondary_id); if (!secondary) { fail(env, "unknown secondary surface handle"); return 0; } }
  if (!primary->matches(static_cast<uint64_t>(generation), StreamType::Type110) ||
      (secondary && !secondary->matches(static_cast<uint64_t>(generation), StreamType::Type111))) {
    fail(env, "surface generation or stream does not match receiver"); return 0;
  }
  std::shared_ptr<claritylink::AuthenticationAuthority> authority;
  if (lab_mode == JNI_TRUE) authority = std::make_shared<SyntheticTestAuthenticationAuthority>();
  else authority = std::make_shared<UnavailableAuthenticationAuthority>();
  auto receiver = std::make_shared<ReceiverGeneration>(static_cast<uint64_t>(generation), primary, secondary, authority);
  if (!receiver->exchange_info(static_cast<uint64_t>(generation))) { fail(env, "authentication or receiver start rejected"); return 0; }
  const jlong id = static_cast<jlong>(receivers.insert(std::move(receiver)));
  if (lab_mode == JNI_TRUE) {
    try { std::lock_guard<std::mutex> lock(registry_mutex); lab_receivers.insert(id); }
    catch (...) { auto failed = receivers.erase(id); if (failed) failed->close(); throw; }
  }
  return id;
} catch (...) { fail(env, "native receiver creation failed"); return 0; }

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_NativeBridge_nativeSetup(JNIEnv* env, jclass, jlong id,
    jlong generation, jint primary_connection, jint secondary_connection, jboolean include_secondary) try {
  if(generation<=0 || primary_connection<=0 || primary_connection>65535 ||
     (include_secondary==JNI_TRUE && (secondary_connection<=0 || secondary_connection>65535 ||
                                      secondary_connection==primary_connection))) {
    fail(env,"invalid stream setup configuration"); return JNI_FALSE;
  }
  std::shared_ptr<ReceiverGeneration> receiver;
  receiver = receivers.get(id);
  if (!receiver) { fail(env, "invalid receiver handle"); return JNI_FALSE; }
  std::vector<StreamConfig> configs; configs.push_back({StreamType::Type110, static_cast<uint16_t>(primary_connection), false});
  if (include_secondary == JNI_TRUE) configs.push_back({StreamType::Type111, static_cast<uint16_t>(secondary_connection), false});
  return receiver->setup(static_cast<uint64_t>(generation), configs) ? JNI_TRUE : JNI_FALSE;
} catch (...) { fail(env, "native receiver setup failed"); return JNI_FALSE; }

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_NativeBridge_nativeTestSetupWithFormat(JNIEnv* env, jclass,
    jlong id, jlong generation, jint primary_connection, jint primary_width,
    jint primary_height, jint secondary_connection, jint secondary_width,
    jint secondary_height, jboolean include_secondary) try {
  if (generation <= 0 || primary_connection <= 0 || primary_connection > 65535 ||
      primary_width <= 0 || primary_height <= 0 || primary_width > 4096 || primary_height > 4096 ||
      (include_secondary == JNI_TRUE && (secondary_connection <= 0 || secondary_connection > 65535 ||
       secondary_connection == primary_connection || secondary_width <= 0 || secondary_height <= 0 ||
       secondary_width > 4096 || secondary_height > 4096))) return JNI_FALSE;
  auto receiver = receivers.get(id);
  bool is_lab = false;
  { std::lock_guard<std::mutex> lock(registry_mutex); is_lab = lab_receivers.count(id) != 0; }
  if (!receiver || !is_lab) return JNI_FALSE;
  std::vector<StreamConfig> configs{{StreamType::Type110,
      static_cast<uint16_t>(primary_connection), false,
      static_cast<uint32_t>(primary_width), static_cast<uint32_t>(primary_height)}};
  if (include_secondary == JNI_TRUE) configs.push_back({StreamType::Type111,
      static_cast<uint16_t>(secondary_connection), false,
      static_cast<uint32_t>(secondary_width), static_cast<uint32_t>(secondary_height)});
  return receiver->setup(static_cast<uint64_t>(generation), configs) ? JNI_TRUE : JNI_FALSE;
} catch (...) { fail(env, "synthetic negotiated-format setup failed"); return JNI_FALSE; }

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_NativeBridge_nativeTestSetupStreamWithFormat(JNIEnv* env, jclass,
    jlong id, jlong generation, jint stream, jint connection, jint width, jint height) try {
  if (generation <= 0 || connection <= 0 || connection > 65535 || !valid_stream(stream) ||
      width <= 0 || height <= 0 || width > 4096 || height > 4096) return JNI_FALSE;
  auto receiver = receivers.get(id);
  bool is_lab = false;
  { std::lock_guard<std::mutex> lock(registry_mutex); is_lab = lab_receivers.count(id) != 0; }
  if (!receiver || !is_lab) return JNI_FALSE;
  const std::vector<StreamConfig> configs{{static_cast<StreamType>(stream),
      static_cast<uint16_t>(connection), false, static_cast<uint32_t>(width),
      static_cast<uint32_t>(height)}};
  return receiver->setup(static_cast<uint64_t>(generation), configs) ? JNI_TRUE : JNI_FALSE;
} catch (...) { fail(env, "synthetic stream reconfiguration failed"); return JNI_FALSE; }

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_NativeBridge_nativeSetupStream(JNIEnv* env, jclass, jlong id,
    jlong generation, jint stream, jint connection) try {
  if (generation <= 0 || connection <= 0 || connection > 65535 || !valid_stream(stream)) {
    fail(env, "invalid single-stream setup configuration"); return JNI_FALSE;
  }
  auto receiver = receivers.get(id); if (!receiver) { fail(env, "invalid receiver handle"); return JNI_FALSE; }
  { std::lock_guard<std::mutex> lock(registry_mutex);
    if (!lab_receivers.count(id)) { fail(env, "single-stream restart is restricted to explicit lab mode"); return JNI_FALSE; } }
  const std::vector<StreamConfig> config{{static_cast<StreamType>(stream), static_cast<uint16_t>(connection), false}};
  return receiver->setup(static_cast<uint64_t>(generation), config) ? JNI_TRUE : JNI_FALSE;
} catch (...) { fail(env, "single-stream setup failed"); return JNI_FALSE; }

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_NativeBridge_nativeSignalEndOfStream(JNIEnv* env, jclass,
    jlong id, jlong generation, jint stream, jlong timestamp) {
  if (generation <= 0 || timestamp < 0 || !valid_stream(stream)) {
    fail(env, "invalid end-of-stream request"); return JNI_FALSE;
  }
  auto receiver = receivers.get(id); bool is_lab = false;
  { std::lock_guard<std::mutex> lock(registry_mutex); is_lab = lab_receivers.count(id) != 0; }
  if (!receiver || !is_lab) { fail(env, "EOS is restricted to an explicit lab receiver"); return JNI_FALSE; }
  return receiver->signal_end_of_stream(static_cast<uint64_t>(generation),
      static_cast<StreamType>(stream), static_cast<uint64_t>(timestamp)) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_NativeBridge_nativeTestIngestSyntheticPacket(JNIEnv* env, jclass,
    jlong id, jlong generation, jbyteArray bytes) try {
  if (!bytes || generation <= 0) { fail(env, "invalid synthetic packet input"); return JNI_FALSE; }
  const jsize n=env->GetArrayLength(bytes);
  if (env->ExceptionCheck()) return JNI_FALSE;
  if (n < 15 || n > 2*1024*1024+15) { fail(env, "synthetic packet length outside bounds"); return JNI_FALSE; }
  std::shared_ptr<ReceiverGeneration> receiver;
  receiver = receivers.get(id);
  bool is_lab = false;
  { std::lock_guard<std::mutex> lock(registry_mutex); is_lab = lab_receivers.count(id) != 0; }
  if (!receiver || !is_lab) {
    fail(env,"synthetic framing is available only to explicit lab-mode receivers"); return JNI_FALSE;
  }
  std::vector<uint8_t> packet(static_cast<size_t>(n));
  env->GetByteArrayRegion(bytes,0,n,reinterpret_cast<jbyte*>(packet.data()));
  if (env->ExceptionCheck()) return JNI_FALSE;
  uint64_t packet_generation=0; StreamType type{}; uint16_t connection=0; std::vector<uint8_t> payload;
  if (!claritylink::parse_media_packet(packet,packet_generation,type,connection,payload) ||
      packet_generation!=static_cast<uint64_t>(generation)) return JNI_FALSE;
  return receiver->ingest(packet_generation,connection,packet,0)?JNI_TRUE:JNI_FALSE;
} catch (...) { fail(env, "synthetic media processing failed"); return JNI_FALSE; }

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_NativeBridge_nativeTestProviderIngestAt(JNIEnv* env, jclass,
    jlong id, jlong generation, jbyteArray codecConfiguration, jbyteArray bytes, jlong timestamp,
    jint width, jint height, jlong streamGeneration) try {
  if (!codecConfiguration || !bytes || generation <= 0 || timestamp < 0 ||
      width <= 0 || height <= 0 || streamGeneration <= 0) return JNI_FALSE;
  auto receiver = receivers.get(id);
  bool is_lab = false;
  { std::lock_guard<std::mutex> lock(registry_mutex); is_lab = lab_receivers.count(id) != 0; }
  if (!receiver || !is_lab) return JNI_FALSE;
  const jsize n = env->GetArrayLength(bytes);
  if (n < 15 || n > 2 * 1024 * 1024 + 15) return JNI_FALSE;
  const jsize config_size = env->GetArrayLength(codecConfiguration);
  if (config_size < 8 || config_size > 64 * 1024) return JNI_FALSE;
  std::vector<uint8_t> config(static_cast<size_t>(config_size));
  env->GetByteArrayRegion(codecConfiguration, 0, config_size,
      reinterpret_cast<jbyte*>(config.data()));
  if (env->ExceptionCheck()) return JNI_FALSE;
  std::vector<uint8_t> packet(static_cast<size_t>(n));
  env->GetByteArrayRegion(bytes, 0, n, reinterpret_cast<jbyte*>(packet.data()));
  if (env->ExceptionCheck()) return JNI_FALSE;
  uint64_t packet_generation = 0; StreamType type{}; uint16_t connection = 0;
  std::vector<uint8_t> payload;
  if (!claritylink::parse_media_packet(packet, packet_generation, type, connection, payload) ||
      packet_generation != static_cast<uint64_t>(generation)) return JNI_FALSE;
  SyntheticTestAuthenticationAuthority authority;
  std::lock_guard<std::mutex> lock(provider_mutex);
  if (receiver->state() == claritylink::SessionState::Closed ||
      receiver->state() == claritylink::SessionState::Closing) {
    fail(env, "receiver teardown has started; provider ingress rejected"); return JNI_FALSE;
  }
  auto found = providers.find(id);
  if (found == providers.end()) {
    auto provider = std::make_unique<claritylink::AuthorizedMediaProvider>(*receiver,
        static_cast<uint64_t>(id), packet_generation, authority, true);
    found = providers.emplace(id, std::move(provider)).first;
  }
  if (!found->second->active()) { fail(env, "synthetic provider is not active"); return JNI_FALSE; }
  // A boolean media-submission API reports stale/non-admitted stream tuples
  // as rejection. Do not turn delayed frames after secondary recreation into
  // a Java exception that can abort the caller's isolation path.
  if (!receiver->admitted_stream(type, connection, packet_generation)) return JNI_FALSE;
  auto result = found->second->enqueue({static_cast<uint64_t>(id), packet_generation,
      static_cast<uint64_t>(streamGeneration), type, connection, static_cast<uint64_t>(timestamp),
      static_cast<uint32_t>(width), static_cast<uint32_t>(height), config, payload});
  if (type == StreamType::Type110 &&
      result == claritylink::AuthorizedMediaProvider::Result::Stale &&
      found->second->bind(type, connection, static_cast<uint64_t>(streamGeneration),
                          static_cast<uint32_t>(width), static_cast<uint32_t>(height)))
    result = found->second->enqueue({static_cast<uint64_t>(id), packet_generation,
        static_cast<uint64_t>(streamGeneration), type, connection, static_cast<uint64_t>(timestamp),
        static_cast<uint32_t>(width), static_cast<uint32_t>(height), config, std::move(payload)});
  if (result == claritylink::AuthorizedMediaProvider::Result::Stale) return JNI_FALSE;
  if (result != claritylink::AuthorizedMediaProvider::Result::Accepted) {
    char message[96]; std::snprintf(message, sizeof(message), "provider enqueue rejected result=%d",
        static_cast<int>(result));
    fail(env, message); return JNI_FALSE;
  }
  const auto drained = found->second->drain_one();
  if (drained != claritylink::AuthorizedMediaProvider::Result::Accepted) {
    char message[96]; std::snprintf(message, sizeof(message), "provider drain rejected result=%d",
        static_cast<int>(drained));
    fail(env, message); return JNI_FALSE;
  }
  return JNI_TRUE;
} catch (...) { fail(env, "synthetic provider ingress failed"); return JNI_FALSE; }

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_NativeBridge_nativeTestIngestSyntheticPacketAt(JNIEnv* env, jclass,
    jlong id, jlong generation, jbyteArray bytes, jlong timestamp) try {
  if (!bytes || generation <= 0 || timestamp < 0) { fail(env, "invalid timestamped synthetic packet input"); return JNI_FALSE; }
  jsize n = env->GetArrayLength(bytes);
  if (n < 15 || n > 2 * 1024 * 1024 + 15) { fail(env, "synthetic packet length outside bounds"); return JNI_FALSE; }
  auto receiver = receivers.get(id); bool is_lab = false;
  { std::lock_guard<std::mutex> lock(registry_mutex); is_lab = lab_receivers.count(id) != 0; }
  if (!receiver || !is_lab) { fail(env, "synthetic ingress requires explicit lab receiver"); return JNI_FALSE; }
  std::vector<uint8_t> packet(static_cast<size_t>(n));
  env->GetByteArrayRegion(bytes, 0, n, reinterpret_cast<jbyte*>(packet.data()));
  if (env->ExceptionCheck()) return JNI_FALSE;
  uint64_t packet_generation = 0; StreamType type{}; uint16_t connection = 0; std::vector<uint8_t> payload;
  if (!claritylink::parse_media_packet(packet, packet_generation, type, connection, payload) ||
      packet_generation != static_cast<uint64_t>(generation)) return JNI_FALSE;
  return receiver->ingest(packet_generation, connection, packet, static_cast<uint64_t>(timestamp)) ? JNI_TRUE : JNI_FALSE;
} catch (...) { fail(env, "timestamped synthetic media processing failed"); return JNI_FALSE; }

// Synthetic test events only. Media submission cannot authorize secondary use.
#if defined(CLARITYLINK_TEST_DIAGNOSTICS)
extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_NativeBridge_nativeTestSecondaryEvent(JNIEnv*, jclass,
    jlong id, jlong generation, jint connection, jlong child, jboolean peerReady) try {
  if (generation <= 0 || child <= 0 || connection <= 0 || connection > 65535) return JNI_FALSE;
  auto receiver = receivers.get(id);
  if (!receiver) return JNI_FALSE;
  {
    std::lock_guard<std::mutex> lock(registry_mutex);
    if (!lab_receivers.count(id)) return JNI_FALSE;
  }
  std::lock_guard<std::mutex> lock(provider_mutex);
  auto found = providers.find(id);
  if (found == providers.end()) return JNI_FALSE;
  auto& provider = *found->second;
  const auto parent = static_cast<uint64_t>(generation);
  const auto stream = static_cast<uint64_t>(child);
  const auto handle = static_cast<uint16_t>(connection);
  uint32_t width = 0, height = 0;
  if (!receiver->admitted_stream_format(StreamType::Type111, handle, parent, width, height))
    return JNI_FALSE;
  if (peerReady) return provider.confirm_peer_authorized(parent, stream) ? JNI_TRUE : JNI_FALSE;
  return provider.bind(StreamType::Type111, handle, stream, width, height) &&
         provider.enable_stream(StreamType::Type111, parent, stream) ? JNI_TRUE : JNI_FALSE;
} catch (...) { return JNI_FALSE; }
#endif

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_NativeBridge_nativeTestProviderEnd(JNIEnv* env, jclass,
    jlong id, jint stream, jlong streamGeneration, jlong timestamp) {
  if (!valid_stream(stream) || streamGeneration <= 0 || timestamp < 0) return JNI_FALSE;
  std::lock_guard<std::mutex> lock(provider_mutex);
  auto found=providers.find(id);
  if (found==providers.end()) return JNI_FALSE;
  return found->second->end_stream(static_cast<StreamType>(stream),
      static_cast<uint64_t>(streamGeneration), static_cast<uint64_t>(timestamp)) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_NativeBridge_nativeTestProviderCloseSecondary(JNIEnv* env, jclass,
    jlong id, jlong streamGeneration) {
  if (streamGeneration <= 0) return JNI_FALSE;
  bool is_lab = false;
  { std::lock_guard<std::mutex> lock(registry_mutex); is_lab = lab_receivers.count(id) != 0; }
  if (!is_lab) { fail(env, "secondary stream close is restricted to an explicit lab receiver"); return JNI_FALSE; }
  std::lock_guard<std::mutex> lock(provider_mutex);
  auto found = providers.find(id);
  if (found == providers.end()) return JNI_FALSE;
  return found->second->close_stream(StreamType::Type111,
      static_cast<uint64_t>(streamGeneration)) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jlong JNICALL
Java_org_claritylink_android_NativeBridge_nativeTestProviderIdentity(JNIEnv* env, jclass, jlong id) {
  bool is_lab = false;
  { std::lock_guard<std::mutex> lock(registry_mutex); is_lab = lab_receivers.count(id) != 0; }
  if (!is_lab) { fail(env, "provider identity is restricted to an explicit lab receiver"); return 0; }
  std::lock_guard<std::mutex> lock(provider_mutex);
  const auto found = providers.find(id);
  if (found == providers.end() || !found->second->active()) return 0;
#if defined(CLARITYLINK_TEST_DIAGNOSTICS)
  return static_cast<jlong>(found->second->test_identity());
#else
  return 0;
#endif
}

extern "C" JNIEXPORT void JNICALL
Java_org_claritylink_android_NativeBridge_nativeDisconnect(JNIEnv* env, jclass, jlong id) {
  auto receiver = receivers.get(id);
  if (!receiver) { fail(env, "invalid or released receiver handle"); return; }
  std::lock_guard<std::mutex> lock(provider_mutex);
  auto provider = providers.find(id);
  if (provider != providers.end()) { provider->second->close(); providers.erase(provider); }
  // Serialize receiver shutdown with persistent provider creation/ingress. Any
  // JNI call that already retained the receiver handle observes Closed after
  // this lock is released and cannot recreate an orphan provider.
  receiver->close();
}

extern "C" JNIEXPORT void JNICALL
Java_org_claritylink_android_NativeBridge_nativeReleaseReceiver(JNIEnv* env, jclass, jlong id) {
  auto receiver = receivers.get(id);
  if (!receiver) { fail(env, "invalid or released receiver handle"); return; }
  {
    std::lock_guard<std::mutex> lock(provider_mutex);
    auto provider = providers.find(id);
    if (provider != providers.end()) { provider->second->close(); providers.erase(provider); }
    receiver->close();
  }
  receiver = receivers.erase(id);
  if (!receiver) { fail(env, "invalid or released receiver handle"); return; }
  { std::lock_guard<std::mutex> lock(registry_mutex); lab_receivers.erase(id); }
}

#if defined(CLARITYLINK_TEST_DIAGNOSTICS)
namespace {
std::mutex active_socket_mutex;
std::map<int, AndroidSocketAdapter*> active_test_sockets;

class ActiveSocketRegistration {
 public:
  ActiveSocketRegistration(AndroidSocketAdapter& socket, int stream) : socket_(&socket), stream_(stream) {
    std::lock_guard<std::mutex> lock(active_socket_mutex);
    if (active_test_sockets.count(stream_) == 0) { active_test_sockets[stream_] = socket_; registered_ = true; }
  }
  ~ActiveSocketRegistration() {
    if (!registered_) return;
    std::lock_guard<std::mutex> lock(active_socket_mutex);
    const auto found=active_test_sockets.find(stream_);
    if (found!=active_test_sockets.end() && found->second == socket_) active_test_sockets.erase(found);
  }
  bool registered() const { return registered_; }
 private:
  AndroidSocketAdapter* socket_;
  int stream_;
  bool registered_ = false;
};

class SocketStreamContext {
 public:
  explicit SocketStreamContext(int stream) { claritylink::android::r7c6test::set_stream_context(stream); }
  ~SocketStreamContext() { claritylink::android::r7c6test::set_stream_context(0); }
};

claritylink::android::r7c6test::Checkpoint test_checkpoint(jint value) {
  using claritylink::android::r7c6test::Checkpoint;
  switch (value) {
    case 1: return Checkpoint::SetupPrimaryAllocated;
    case 2: return Checkpoint::SetupSecondaryAllocated;
    case 3: return Checkpoint::DecodePrimaryBeforePost;
    case 4: return Checkpoint::DecodeSecondaryBeforePost;
    case 5: return Checkpoint::SocketReadActive;
    case 6: return Checkpoint::SocketWriteActive;
    default: throw std::invalid_argument("unknown R7C6 checkpoint");
  }
}
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_R7C6TestBridge_armCheckpoint(JNIEnv* env, jclass,
    jint checkpoint, jlong generation, jint stream, jint timeout_ms) {
  try {
    return claritylink::android::r7c6test::arm(test_checkpoint(checkpoint),
        static_cast<uint64_t>(generation), stream, static_cast<uint32_t>(timeout_ms)) ? JNI_TRUE : JNI_FALSE;
  } catch (...) { fail(env, "invalid R7C6 checkpoint arm request"); return JNI_FALSE; }
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_R7C6TestBridge_waitForCheckpoint(JNIEnv* env, jclass,
    jint checkpoint, jlong generation, jint stream, jint timeout_ms) {
  try {
    if (checkpoint == 0 && generation == 0 && stream == 0)
      return claritylink::android::r7c6test::wait_idle(static_cast<uint32_t>(timeout_ms)) ? JNI_TRUE : JNI_FALSE;
    return claritylink::android::r7c6test::wait_reached(test_checkpoint(checkpoint),
        static_cast<uint64_t>(generation), stream, static_cast<uint32_t>(timeout_ms)) ? JNI_TRUE : JNI_FALSE;
  } catch (...) { fail(env, "invalid R7C6 checkpoint wait request"); return JNI_FALSE; }
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_R7C6TestBridge_releaseCheckpoint(JNIEnv* env, jclass,
    jint checkpoint, jlong generation, jint stream) {
  try {
    return claritylink::android::r7c6test::release(test_checkpoint(checkpoint),
        static_cast<uint64_t>(generation), stream) ? JNI_TRUE : JNI_FALSE;
  } catch (...) { fail(env, "invalid R7C6 checkpoint release request"); return JNI_FALSE; }
}

extern "C" JNIEXPORT void JNICALL
Java_org_claritylink_android_R7C6TestBridge_clearCheckpoints(JNIEnv*, jclass) {
  claritylink::android::r7c6test::clear();
}

extern "C" JNIEXPORT void JNICALL
Java_org_claritylink_android_R7C6TestBridge_requestReceiverClose(JNIEnv* env, jclass,
    jlong receiver_handle, jint stream) {
  auto receiver = receivers.get(receiver_handle);
  if (!receiver) { fail(env, "invalid receiver for cancellation request"); return; }
  if (stream == 0) receiver->request_close();
  else if (stream == 110) receiver->request_close_stream(StreamType::Type110);
  else if (stream == 111) receiver->request_close_stream(StreamType::Type111);
  else fail(env, "invalid stream for cancellation request");
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_R7C6TestBridge_setupStream(JNIEnv* env, jclass,
    jlong receiver_handle, jlong generation, jint stream, jint connection) {
  if (generation <= 0 || connection <= 0 || connection > 65535 ||
      (stream != 110 && stream != 111)) {
    fail(env, "invalid diagnostic stream setup request");
    return JNI_FALSE;
  }
  auto receiver = receivers.get(receiver_handle);
  if (!receiver) { fail(env, "invalid receiver for diagnostic stream setup"); return JNI_FALSE; }
  const auto type = static_cast<StreamType>(stream);
  const std::vector<StreamConfig> config{{type, static_cast<uint16_t>(connection), false}};
  return receiver->setup(static_cast<uint64_t>(generation), config) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_org_claritylink_android_R7C6TestBridge_closeStream(JNIEnv* env, jclass,
    jlong receiver_handle, jint stream) {
  if (stream != 111) { fail(env, "R7D stream restart hook is restricted to Type111"); return; }
  auto receiver = receivers.get(receiver_handle);
  if (!receiver) { fail(env, "invalid receiver for Type111 restart"); return; }
  receiver->close_stream(StreamType::Type111);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_R7C3TestBridge_receiveSocketFrame(JNIEnv* env, jclass,
    jlong id, jlong generation, jstring address, jint port, jint timeout_ms, jint stream) {
  // This seam is compiled only into the isolated x86 test library.  The socket
  // adapter itself is the same production class linked into the ARM library.
  if (env->ExceptionCheck()) return JNI_FALSE;
  if (!address || generation <= 0 || port <= 0 || port > 65535 || timeout_ms <= 0 || timeout_ms > 30000 ||
      (stream != 110 && stream != 111)) {
    fail(env, "invalid test socket request"); return JNI_FALSE;
  }
  const char* ipv4 = env->GetStringUTFChars(address, nullptr);
  if (env->ExceptionCheck() || !ipv4) return JNI_FALSE;
  std::string numeric;
  try { numeric.assign(ipv4); }
  catch (...) { env->ReleaseStringUTFChars(address, ipv4); fail(env, "test socket address allocation failed"); return JNI_FALSE; }
  env->ReleaseStringUTFChars(address, ipv4);
  if (env->ExceptionCheck()) return JNI_FALSE;
  if (numeric != "127.0.0.1") { fail(env, "test socket is restricted to 127.0.0.1"); return JNI_FALSE; }
  try {
    auto receiver = receivers.get(id);
    if (!receiver) { fail(env, "invalid socket receiver handle"); return JNI_FALSE; }
    bool is_lab = false;
    { std::lock_guard<std::mutex> lock(registry_mutex); is_lab = lab_receivers.count(id) != 0; }
    if (!is_lab) { fail(env, "socket LAB ingress requires explicit lab mode"); return JNI_FALSE; }
    AndroidSocketAdapter socket;
    ActiveSocketRegistration registration(socket, stream);
    if (!registration.registered()) { fail(env, "another diagnostic socket operation is active"); return JNI_FALSE; }
    SocketStreamContext stream_context(stream);
    claritylink::android::SocketEndpoint endpoint{numeric, "127.0.0.1",
      static_cast<uint16_t>(port), static_cast<uint32_t>(timeout_ms), static_cast<uint64_t>(generation)};
    const auto fail_scope = [&]() {
      socket.shutdown(); socket.close();
      if (stream == 111) receiver->close_stream(StreamType::Type111);
      else receiver->close();
      return JNI_FALSE;
    };
    __android_log_print(ANDROID_LOG_INFO, "ClarityLinkR7C2", "R7C3_SOCKET before_connect generation=%lld port=%d", static_cast<long long>(generation), port);
    if (!socket.connect(endpoint)) return fail_scope();
    __android_log_print(ANDROID_LOG_INFO, "ClarityLinkR7C2", "R7C3_SOCKET connected");
    // Read the bounded LAB packet header and body with explicit partial-read
    // handling.  Maximum packet size matches the receiver's synthetic limit.
    std::vector<uint8_t> packet(15);
    size_t used = 0;
    auto read_exact = [&](uint8_t* out, size_t count) {
      size_t offset = 0;
      while (offset < count) {
        int n = socket.read(out + offset, count - offset, static_cast<uint64_t>(generation));
        if (n <= 0) return false;
        offset += static_cast<size_t>(n);
      }
      return true;
    };
    if (!read_exact(packet.data(), packet.size())) return fail_scope();
    const uint32_t payload_size = (static_cast<uint32_t>(packet[11]) << 24) |
      (static_cast<uint32_t>(packet[12]) << 16) | (static_cast<uint32_t>(packet[13]) << 8) | packet[14];
    __android_log_print(ANDROID_LOG_INFO, "ClarityLinkR7C2", "R7C3_SOCKET header=%02x%02x%02x%02x payload=%u", packet[11], packet[12], packet[13], packet[14], payload_size);
    if (payload_size == 0 || payload_size > 2u * 1024u * 1024u) return fail_scope();
    used = packet.size(); packet.resize(used + payload_size);
    if (!read_exact(packet.data() + used, payload_size)) return fail_scope();
    uint64_t packet_generation = 0; StreamType type{}; uint16_t connection = 0; std::vector<uint8_t> payload;
    if (!claritylink::parse_media_packet(packet, packet_generation, type, connection, payload) ||
        packet_generation != static_cast<uint64_t>(generation) || static_cast<int>(type) != stream) return fail_scope();
    __android_log_print(ANDROID_LOG_INFO, "ClarityLinkR7C2", "R7C3_SOCKET parsed bytes=%zu stream=%d", packet.size(), static_cast<int>(type));
    socket.shutdown(); socket.close();
    const bool ingested = receiver->ingest(packet_generation, connection, packet, 0);
    __android_log_print(ANDROID_LOG_INFO, "ClarityLinkR7C2", "R7C3_SOCKET ingested=%d", ingested ? 1 : 0);
    return ingested ? JNI_TRUE : fail_scope();
  } catch (...) { fail(env, "native test socket frame failed"); return JNI_FALSE; }
}

extern "C" JNIEXPORT void JNICALL
Java_org_claritylink_android_R7C6TestBridge_shutdownActiveSocket(JNIEnv* env, jclass) {
  std::lock_guard<std::mutex> lock(active_socket_mutex);
  // Activity teardown can race the readers' normal completion. In that case
  // their scoped adapters have already unregistered and there is nothing left
  // to shut down; keep this test-only cleanup hook idempotent.
  for (const auto& entry : active_test_sockets) if(entry.second) entry.second->shutdown();
}

extern "C" JNIEXPORT jint JNICALL
Java_org_claritylink_android_R7C6TestBridge_connectAndWrite(JNIEnv* env, jclass,
    jstring address, jint port, jlong generation, jint stream, jbyteArray bytes, jint timeout_ms) {
  if (env->ExceptionCheck() || !address || !bytes || generation <= 0 ||
      (stream != 110 && stream != 111) || port <= 0 || port > 65535 ||
      timeout_ms <= 0 || timeout_ms > 30000) { fail(env, "invalid socket write probe"); return -1; }
  const char* text = env->GetStringUTFChars(address, nullptr);
  if (env->ExceptionCheck() || !text) return -1;
  std::string host;
  try { host.assign(text); }
  catch (...) { env->ReleaseStringUTFChars(address, text); fail(env, "socket probe address allocation failed"); return -1; }
  env->ReleaseStringUTFChars(address, text);
  if (host != "127.0.0.1") { fail(env, "socket write probe restricted to loopback"); return -1; }
  const jsize size = env->GetArrayLength(bytes);
  if (env->ExceptionCheck() || size <= 0 || size > 1024 * 1024) { fail(env, "socket write payload outside bounds"); return -1; }
  std::vector<uint8_t> data(static_cast<size_t>(size));
  env->GetByteArrayRegion(bytes, 0, size, reinterpret_cast<jbyte*>(data.data()));
  if (env->ExceptionCheck()) return -1;
  AndroidSocketAdapter socket;
  ActiveSocketRegistration registration(socket, stream);
  if (!registration.registered()) { fail(env, "another diagnostic socket operation is active"); return -1; }
  SocketStreamContext stream_context(stream);
  claritylink::android::SocketEndpoint endpoint{host, "127.0.0.1", static_cast<uint16_t>(port),
      static_cast<uint32_t>(timeout_ms), static_cast<uint64_t>(generation)};
  if (!socket.connect(endpoint)) return -1;
  const int written = socket.write(data.data(), data.size(), static_cast<uint64_t>(generation));
  socket.close();
  return written;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_R7C3TestBridge_pendingExceptionProbe(JNIEnv* env, jclass) {
  if (env->ExceptionCheck()) return JNI_FALSE;
  jclass type = env->FindClass("java/lang/IllegalArgumentException");
  if (env->ExceptionCheck() || !type) return JNI_FALSE;
  env->ThrowNew(type, "R7C3 pending-exception probe");
  if (env->ExceptionCheck()) { env->DeleteLocalRef(type); return JNI_TRUE; }
  env->DeleteLocalRef(type);
  return JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_claritylink_android_R7C3TestBridge_lookupFailureProbe(JNIEnv* env, jclass) {
  if (env->ExceptionCheck()) return JNI_FALSE;
  env->FindClass("org/claritylink/test/DeliberatelyMissingHelper");
  if (env->ExceptionCheck()) return JNI_TRUE; // Preserve ClassNotFoundException; perform no dependent JNI call.
  return JNI_FALSE;
}

extern "C" JNIEXPORT jint JNICALL
Java_org_claritylink_android_R7C3TestBridge_openSocketDescriptorCount(JNIEnv*, jclass) {
  DIR* directory = opendir("/proc/self/fd");
  if (!directory) return -1;
  int count = 0;
  while (dirent* entry = readdir(directory)) {
    if (entry->d_name[0] == '.') continue;
    char path[64];
    std::snprintf(path, sizeof(path), "/proc/self/fd/%s", entry->d_name);
    char target[128];
    const ssize_t size = readlink(path, target, sizeof(target) - 1);
    if (size > 0) {
      target[size] = '\0';
      if (std::strncmp(target, "socket:[", 8) == 0) ++count;
    }
  }
  closedir(directory);
  return count;
}

extern "C" JNIEXPORT jlongArray JNICALL
Java_org_claritylink_android_R7C3TestBridge_lastFrameLatencies(JNIEnv* env, jclass, jlong id) {
  auto receiver=receivers.get(id);
  if(!receiver) { fail(env, "invalid receiver for frame timing probe"); return nullptr; }
  const auto times=receiver->last_frame_timing_ns();
  const jlong values[2]={static_cast<jlong>(times.first),static_cast<jlong>(times.second)};
  jlongArray result=env->NewLongArray(2);
  if(env->ExceptionCheck()||!result)return nullptr;
  env->SetLongArrayRegion(result,0,2,values);
  return env->ExceptionCheck()?nullptr:result;
}

extern "C" JNIEXPORT jlongArray JNICALL
Java_org_claritylink_android_NativeBridge_nativeDebugResourceCounts(JNIEnv* env, jclass) {
  jlong streams = 0, decoders = 0, listeners = 0, display_owners = 0;
  const auto active_receivers = receivers.values_snapshot();
  for (const auto& receiver : active_receivers) {
    const auto r = receiver->resources();
    streams += static_cast<jlong>(r.streams);
    decoders += static_cast<jlong>(r.decoders);
    listeners += static_cast<jlong>(r.listeners);
    display_owners += static_cast<jlong>(r.display_ownership);
  }
  const jlong counts[8] = {
    static_cast<jlong>(receivers.size()),
    static_cast<jlong>(surfaces.size()),
    global_jni_refs.load(), // Active factory and per-stream decoder references.
    static_cast<jlong>(0), // Native-to-Java workers: this bridge creates none.
    streams, decoders, listeners, display_owners
  };
  jlongArray result = env->NewLongArray(8);
  if (env->ExceptionCheck() || !result) return nullptr;
  env->SetLongArrayRegion(result, 0, 8, counts);
  return env->ExceptionCheck() ? nullptr : result;
}
#endif
