#include "claritylink/authorized_media_provider.hpp"

extern "C" {
#include "honda_setup_bridge.h"
#include "honda_setup_transport.h"
}

#include <cstdint>
#include <atomic>
#include <arpa/inet.h>
#include <chrono>
#include <condition_variable>
#include <cerrno>
#include <fcntl.h>
#include <mutex>
#include <netinet/in.h>
#include <sys/socket.h>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace claritylink;

namespace {

void check(bool condition, int line) {
  if (!condition)
    throw std::runtime_error("bridge/provider assertion failed at line " +
                             std::to_string(line));
}
#define CHECK(condition) check((condition), __LINE__)

struct DecoderProbe {
  int close_count = 0;
  int decode_count = 0;
  std::mutex close_mutex;
  std::condition_variable close_condition;
  bool block_close = false;
  bool close_entered = false;
  bool release_close = false;
};

class TestDecoder final : public EncodedVideoDecoder {
 public:
  explicit TestDecoder(std::shared_ptr<DecoderProbe> probe)
      : probe_(std::move(probe)) {}
  bool configure_stream(const std::vector<uint8_t>& config, uint32_t width,
                        uint32_t height, uint64_t stream_generation) noexcept override {
    return !config.empty() && width > 0 && height > 0 && stream_generation > 0;
  }
  int decode(const std::vector<uint8_t>&, uint64_t, uint64_t) noexcept override {
    ++probe_->decode_count;
    return 1;
  }
  int signal_end_of_stream(uint64_t, uint64_t) noexcept override { return 0; }
  void close() noexcept override {
    {
      std::unique_lock<std::mutex> lock(probe_->close_mutex);
      probe_->close_entered = true;
      probe_->close_condition.notify_all();
      probe_->close_condition.wait(lock, [this] {
        return !probe_->block_close || probe_->release_close;
      });
    }
    ++probe_->close_count;
  }

 private:
  std::shared_ptr<DecoderProbe> probe_;
};

class TestDecoderFactory final : public EncodedVideoDecoderFactory {
 public:
  TestDecoderFactory(std::shared_ptr<DecoderProbe> primary,
                     std::shared_ptr<DecoderProbe> secondary)
      : primary_(std::move(primary)), secondary_(std::move(secondary)) {}
  std::unique_ptr<EncodedVideoDecoder> create(StreamType type,
                                               uint64_t) override {
    if (type == StreamType::Type111 && reentrant_provider) {
      if (revoke_parent_during_create) {
        parent_withdraw_during_creation =
            reentrant_provider->withdraw_parent_type111(
                reentrant_parent_generation);
      }
      reentrant_reader = std::thread([this] {
        (void)reentrant_provider->active();
        reentrant_reader_finished.store(true);
      });
      const auto deadline = std::chrono::steady_clock::now() +
                            std::chrono::milliseconds(100);
      while (!reentrant_reader_finished.load() &&
             std::chrono::steady_clock::now() < deadline)
        std::this_thread::yield();
      reentered_provider_during_creation = reentrant_reader_finished.load();
    }
    return std::make_unique<TestDecoder>(type == StreamType::Type110
                                             ? primary_
                                             : secondary_);
  }

  AuthorizedMediaProvider* reentrant_provider = nullptr;
  uint64_t reentrant_parent_generation = 42;
  std::thread reentrant_reader;
  std::atomic<bool> reentrant_reader_finished{false};
  bool reentered_provider_during_creation = false;
  bool revoke_parent_during_create = false;
  bool parent_withdraw_during_creation = false;

 private:
  std::shared_ptr<DecoderProbe> primary_;
  std::shared_ptr<DecoderProbe> secondary_;
};

struct Response {
  const void* child = nullptr;
  uint16_t data_port = 0;
};

struct BridgeFixture {
  ReceiverGeneration& receiver;
  AuthorizedMediaProvider& provider;
  const AuthenticationAuthority& authority;
  uint16_t connection_id = 11;
  uint64_t stream_generation = 2;
  uint64_t parent_generation = 42;
  int request_token = 1;
  int capability_token = 2;
  int child_entry = 3;
  int transaction = 4;
  CLHondaSetupBridgeResult* reentrant_result = nullptr;
  CLHondaBridgeCode reentrant_parent_end_code =
      CL_HONDA_BRIDGE_INVALID_ARGUMENT;
  bool reenter_parent_end_from_commit = false;
  bool reenter_parent_end_from_rollback = false;
  bool reenter_parent_end_from_withdraw = false;
  bool reenter_parent_end_from_authorize = false;
  bool fail_commit = false;
  bool use_transport_adapter = false;
  bool reject_next_peer = false;
  int peer_authorization_calls = 0;
  int peer_admission_calls = 0;
  int last_authorized_fd = -1;
  uint16_t candidate_port = 0;
  CLHondaSetupTransportSetupAdapter transport_adapter{};
  CLNativeSetupOps provider_ops{};
  CLNativeSetupOps transport_ops{};
  int child_withdraw_calls = 0;
  int parent_withdraw_calls = 0;
  int stock_response_release_calls = 0;
  int candidate_response_release_calls = 0;
  Response stock_response{};
  Response candidate_response{};
  bool child_bound = false;
  CLHondaSetupBridgeBindings bindings{};

  BridgeFixture(ReceiverGeneration& receiver_owner,
                AuthorizedMediaProvider& media_provider,
                const AuthenticationAuthority& synthetic_authority)
      : receiver(receiver_owner), provider(media_provider),
        authority(synthetic_authority) {
    bindings.context = this;
    bindings.original_setup = original_setup;
    bindings.extract_type111 = extract_type111;
    bindings.build_response_candidate = build_candidate;
    bindings.release_response = release_response;
    bindings.type111_ops.context = this;
    bindings.type111_ops.validate_type111 = validate_type111;
    bindings.type111_ops.prepare_type111 = prepare_type111;
    bindings.type111_ops.commit_type111 = commit_type111;
    bindings.type111_ops.enable_type111 = enable_type111;
    bindings.type111_ops.rollback_type111 = rollback_type111;
    bindings.type111_ops.withdraw_type111 = withdraw_type111;
    bindings.type111_ops.withdraw_parent_type111 = withdraw_parent_type111;
  }

  static int32_t original_setup(void* session, const void* request,
                                void** response) {
    auto* self = static_cast<BridgeFixture*>(session);
    if (!self || request != &self->request_token || !response) return -1;
    *response = &self->stock_response;
    return 0;
  }

  static int32_t factory_setup(void* context,
                               const CLNativeSetupRequest* request,
                               const void** response) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self || !request || request->stream_type != 110 || !response)
      return -1;
    *response = &self->stock_response;
    return 0;
  }

  static CLHondaExtractStatus extract_type111(
      void* context, void* session, const void* request,
      CLNativeSetupRequest* output, size_t* count) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self || session != self || request != &self->request_token ||
        !output || !count)
      return CL_HONDA_EXTRACT_INVALID;
    output->stream_type = 111;
    output->parent_session = self;
    output->parent_generation = self->parent_generation;
    output->stream_connection = reinterpret_cast<const void*>(
        static_cast<uintptr_t>(self->connection_id));
    output->stream_generation = self->stream_generation;
    output->accepted_auxiliary_capability = &self->capability_token;
    output->opaque_request = request;
    *count = 1;
    return CL_HONDA_EXTRACT_ONE_TYPE111;
  }

  static int32_t build_candidate(void* context, const void* stock,
                                 const void* child, void** output) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self || stock != &self->stock_response || !child || !output)
      return -1;
    const void* media_entry = child;
    self->candidate_port = 0;
    if (self->use_transport_adapter) {
      if (cl_honda_setup_transport_candidate_data_port(
              child, self->parent_generation, self->stream_generation,
              &self->candidate_port) != CL_HONDA_SETUP_TRANSPORT_OK ||
          cl_honda_setup_transport_candidate_media_entry(
              child, self->parent_generation, self->stream_generation,
              &media_entry) != CL_HONDA_SETUP_TRANSPORT_OK ||
          media_entry != &self->child_entry || self->candidate_port == 0)
        return -1;
    } else if (child != &self->child_entry) {
      return -1;
    }
    self->candidate_response.child = media_entry;
    self->candidate_response.data_port = self->candidate_port;
    *output = &self->candidate_response;
    return 0;
  }

  static int32_t authorize_peer(void* context, int32_t accepted_fd,
                                uint64_t parent_generation,
                                uint64_t stream_generation) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self || accepted_fd < 0 ||
        !self->authority.synthetic_test_authority() ||
        parent_generation != self->parent_generation ||
        stream_generation != self->stream_generation)
      return 0;
    ++self->peer_authorization_calls;
    self->last_authorized_fd = accepted_fd;
    if (self->reenter_parent_end_from_authorize && self->reentrant_result) {
      self->reenter_parent_end_from_authorize = false;
      self->reentrant_parent_end_code =
          cl_honda_setup_bridge_parent_ended(self->reentrant_result);
    }
    if (self->reject_next_peer) {
      self->reject_next_peer = false;
      return 0;
    }
    return 1;
  }

  static int32_t admit_authorized_peer(void* context,
                                       uint64_t parent_generation,
                                       uint64_t stream_generation) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self || parent_generation != self->parent_generation ||
        stream_generation != self->stream_generation)
      return 0;
    ++self->peer_admission_calls;
    return self->provider.confirm_peer_authorized(parent_generation,
                                                    stream_generation)
               ? 1
               : 0;
  }

  void enable_transport_adapter() {
    provider_ops = bindings.type111_ops;
    provider_ops.factory_setup = factory_setup;
    if (cl_honda_setup_transport_setup_adapter_init(
            &transport_adapter, &provider_ops, "127.0.0.1", authorize_peer,
            this, admit_authorized_peer, this, &transport_ops) !=
        CL_HONDA_SETUP_TRANSPORT_OK)
      throw std::runtime_error("transport adapter initialization failed");
    use_transport_adapter = true;
    bindings.type111_ops = transport_ops;
  }

  CLHondaSetupTransportResult accept_peer() {
    if (!use_transport_adapter || candidate_port == 0)
      return CL_HONDA_SETUP_TRANSPORT_INVALID_STATE;
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return CL_HONDA_SETUP_TRANSPORT_SOCKET_FAILED;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(candidate_port);
    if (connect(fd, reinterpret_cast<const sockaddr*>(&address),
                static_cast<socklen_t>(sizeof(address))) != 0) {
      close(fd);
      return CL_HONDA_SETUP_TRANSPORT_ACCEPT_FAILED;
    }
    const auto result = cl_honda_setup_transport_setup_accept(
        &transport_adapter, parent_generation, stream_generation, 1000);
    close(fd);
    return result;
  }

  static void release_response(void* context, void* response) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self) return;
    if (response == &self->stock_response)
      ++self->stock_response_release_calls;
    else if (response == &self->candidate_response)
      ++self->candidate_response_release_calls;
  }

  static CLNativeReadiness validate_type111(
      void* context, const CLNativeSetupRequest* request) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self || !self->authority.synthetic_test_authority() || !request ||
        request->parent_session != self ||
        request->parent_generation != self->parent_generation ||
        request->stream_type != 111 ||
        request->stream_generation != self->stream_generation ||
        reinterpret_cast<uintptr_t>(request->stream_connection) !=
            self->connection_id ||
        request->accepted_auxiliary_capability != &self->capability_token)
      return CL_NATIVE_READINESS_AUTHORITY_UNAVAILABLE;
    return CL_NATIVE_READINESS_READY;
  }

  static CLNativePrepareStatus prepare_type111(
      void* context, const CLNativeSetupRequest* request,
      void** transaction_out, const void** candidate_out) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self || !request || !transaction_out || !candidate_out ||
        request->stream_type != 111 ||
        request->parent_generation != self->parent_generation ||
        request->stream_generation != self->stream_generation ||
        reinterpret_cast<uintptr_t>(request->stream_connection) !=
            self->connection_id)
      return CL_NATIVE_PREPARE_ERROR;
    if (!self->provider.stage_type111(request->parent_generation,
            request->stream_generation, self->connection_id, 64, 64))
      return CL_NATIVE_PREPARE_NOT_READY;
    *transaction_out = &self->transaction;
    *candidate_out = &self->child_entry;
    return CL_NATIVE_PREPARE_READY;
  }

  static int32_t commit_type111(void* context, void* transaction) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self || transaction != &self->transaction || self->child_bound ||
        self->fail_commit)
      return -1;
    self->child_bound = true;
    if (self->reenter_parent_end_from_commit && self->reentrant_result) {
      CLHondaSetupBridgeResult* result = self->reentrant_result;
      self->reentrant_result = nullptr;
      self->reentrant_parent_end_code =
          cl_honda_setup_bridge_parent_ended(result);
    }
    return 0;
  }

  static int32_t enable_type111(void* context, uint64_t parent_generation,
                                uint64_t stream_generation) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self || !self->child_bound ||
        parent_generation != self->parent_generation ||
        stream_generation != self->stream_generation ||
        !self->provider.enable_stream(StreamType::Type111, parent_generation,
                                      stream_generation))
      return -1;
    if (self->reentrant_result) {
      CLHondaSetupBridgeResult* result = self->reentrant_result;
      self->reentrant_result = nullptr;
      self->reentrant_parent_end_code =
          cl_honda_setup_bridge_parent_ended(result);
    }
    return 0;
  }

  static void rollback_type111(void* context, void*, const void*) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self) return;
    self->provider.close_stream(StreamType::Type111, self->stream_generation);
    self->child_bound = false;
    if (self->reenter_parent_end_from_rollback && self->reentrant_result) {
      CLHondaSetupBridgeResult* result = self->reentrant_result;
      self->reentrant_result = nullptr;
      self->reentrant_parent_end_code =
          cl_honda_setup_bridge_parent_ended(result);
    }
  }

  static int32_t withdraw_type111(void* context, uint64_t parent_generation,
                                  uint64_t stream_generation) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self || parent_generation != self->parent_generation) return -1;
    ++self->child_withdraw_calls;
    const bool closed = self->provider.close_stream(StreamType::Type111,
                                                     stream_generation);
    if (closed && stream_generation == self->stream_generation)
      self->child_bound = false;
    if (self->reenter_parent_end_from_withdraw && self->reentrant_result) {
      CLHondaSetupBridgeResult* result = self->reentrant_result;
      self->reentrant_result = nullptr;
      self->reentrant_parent_end_code =
          cl_honda_setup_bridge_parent_ended(result);
    }
    return closed ? 0 : -1;
  }

  static int32_t withdraw_parent_type111(void* context,
                                         uint64_t parent_generation) {
    auto* self = static_cast<BridgeFixture*>(context);
    if (!self || parent_generation != self->parent_generation) return -1;
    ++self->parent_withdraw_calls;
    const bool closed = self->provider.withdraw_parent_type111(parent_generation);
    if (closed) self->child_bound = false;
    return closed ? 0 : -1;
  }
};

AuthorizedMediaProvider::Unit media_unit(StreamType type, uint16_t id,
                                          uint64_t stream_generation) {
  return {7, 42, stream_generation, type, id, 100,
          type == StreamType::Type110 ? 32U : 64U,
          type == StreamType::Type110 ? 32U : 64U,
          {0, 0, 0, 1, 0x67}, {0, 0, 0, 1, 0x65}};
}

CLHondaBridgeCode prepare_and_commit(BridgeFixture& fixture,
                                     CLHondaSetupBridgeResult& result) {
  if (cl_honda_setup_bridge_call(&fixture.bindings, 1, &fixture,
                                 &fixture.request_token, &result) !=
      CL_HONDA_BRIDGE_TYPE111_PENDING)
    return result.code;
  if (cl_honda_setup_bridge_complete(&result, 1) !=
      CL_HONDA_BRIDGE_PENDING_DELIVERY)
    return result.code;
  return cl_honda_setup_bridge_delivery(&result, CL_HONDA_DELIVERY_SENT);
}

void run_external_primary() {
  auto authority = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary = std::make_shared<DecoderProbe>();
  auto child = std::make_shared<DecoderProbe>();
  ReceiverGeneration receiver(42, std::make_shared<MemoryFrameSink>(),
      std::make_shared<MemoryFrameSink>(), authority,
      std::make_shared<TestDecoderFactory>(primary, child));
  CHECK(receiver.exchange_info(42));
  AuthorizedMediaProvider provider(receiver, 7, 42, *authority, true);
  BridgeFixture fixture(receiver, provider, *authority);
  fixture.enable_transport_adapter();
  CLHondaSetupBridgeResult result{};
  CHECK(!provider.stage_type111(41, 2, 11, 64, 64));
  CHECK(prepare_and_commit(fixture, result) == CL_HONDA_BRIDGE_TYPE111_COMMITTED);
  CHECK(receiver.resources().streams == 1);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 11, 2)) ==
        AuthorizedMediaProvider::Result::Stale);
  CHECK(fixture.accept_peer() == CL_HONDA_SETUP_TRANSPORT_OK);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 11, 2)) ==
        AuthorizedMediaProvider::Result::Accepted);
  CHECK(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  CHECK(child->decode_count == 1);
  CHECK(cl_honda_setup_bridge_parent_ended(&result) == CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(!provider.stage_type111(42, 3, 12, 64, 64));
  CHECK(receiver.resources().streams == 0);
  CHECK(child->close_count == 1 && primary->close_count == 0);
  provider.close();
  receiver.close();
}

void run_reentrant_decoder_creation() {
  auto authority = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary = std::make_shared<DecoderProbe>();
  auto child = std::make_shared<DecoderProbe>();
  auto factory = std::make_shared<TestDecoderFactory>(primary, child);
  ReceiverGeneration receiver(42, std::make_shared<MemoryFrameSink>(),
      std::make_shared<MemoryFrameSink>(), authority, factory);
  CHECK(receiver.exchange_info(42));
  AuthorizedMediaProvider provider(receiver, 7, 42, *authority, true);
  factory->reentrant_provider = &provider;

  // A decoder factory callback reads provider state from another thread.
  // It must finish before decoder creation returns; otherwise stage_type111
  // still holds the provider mutex across the callback.
  CHECK(provider.stage_type111(42, 2, 11, 64, 64));
  if (factory->reentrant_reader.joinable())
    factory->reentrant_reader.join();
  CHECK(factory->reentered_provider_during_creation);
  CHECK(factory->reentrant_reader_finished.load());
  CHECK(receiver.resources().streams == 1);
  CHECK(receiver.admitted_stream(StreamType::Type111, 11, 42));
  CHECK(!receiver.admitted_stream(StreamType::Type110, 10, 42));
  CHECK(provider.close_stream(StreamType::Type111, 2));
  CHECK(receiver.resources().streams == 0);
  CHECK(child->close_count == 1 && primary->close_count == 0);
  provider.close();
  receiver.close();

  auto revocation_authority =
      std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto revocation_primary = std::make_shared<DecoderProbe>();
  auto revocation_child = std::make_shared<DecoderProbe>();
  auto revocation_factory = std::make_shared<TestDecoderFactory>(
      revocation_primary, revocation_child);
  ReceiverGeneration revocation_receiver(43,
      std::make_shared<MemoryFrameSink>(),
      std::make_shared<MemoryFrameSink>(), revocation_authority,
      revocation_factory);
  CHECK(revocation_receiver.exchange_info(43));
  AuthorizedMediaProvider revocation_provider(
      revocation_receiver, 8, 43, *revocation_authority, true);
  revocation_factory->reentrant_provider = &revocation_provider;
  revocation_factory->reentrant_parent_generation = 43;
  revocation_factory->revoke_parent_during_create = true;
  CHECK(!revocation_provider.stage_type111(43, 2, 12, 64, 64));
  if (revocation_factory->reentrant_reader.joinable())
    revocation_factory->reentrant_reader.join();
  CHECK(revocation_factory->parent_withdraw_during_creation);
  CHECK(revocation_receiver.resources().streams == 0);
  CHECK(!revocation_receiver.admitted_stream(StreamType::Type111, 12, 43));
  CHECK(!revocation_provider.stage_type111(43, 3, 13, 64, 64));
  revocation_provider.close();
  revocation_receiver.close();
}

void run_bind_during_secondary_teardown() {
  auto authority = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary = std::make_shared<DecoderProbe>();
  auto secondary = std::make_shared<DecoderProbe>();
  auto factory = std::make_shared<TestDecoderFactory>(primary, secondary);
  ReceiverGeneration receiver(42, std::make_shared<MemoryFrameSink>(),
      std::make_shared<MemoryFrameSink>(), authority, factory);
  CHECK(receiver.exchange_info(42));
  AuthorizedMediaProvider provider(receiver, 7, 42, *authority, true);
  CHECK(provider.stage_type111(42, 2, 11, 64, 64));

  {
    std::lock_guard<std::mutex> lock(secondary->close_mutex);
    secondary->block_close = true;
  }
  bool close_result = false;
  std::thread teardown([&] {
    close_result = provider.close_stream(StreamType::Type111, 2);
  });
  bool close_entered = false;
  {
    std::unique_lock<std::mutex> lock(secondary->close_mutex);
    close_entered = secondary->close_condition.wait_for(
        lock, std::chrono::seconds(1), [&] { return secondary->close_entered; });
  }

  std::atomic<bool> bind_finished{false};
  bool rebound = true;
  std::thread binder([&] {
    rebound = provider.bind(StreamType::Type111, 11, 3, 64, 64);
    bind_finished.store(true);
  });
  const auto bind_deadline = std::chrono::steady_clock::now() +
                             std::chrono::milliseconds(200);
  while (!bind_finished.load() &&
         std::chrono::steady_clock::now() < bind_deadline)
    std::this_thread::yield();
  const bool bind_finished_before_close = bind_finished.load();
  {
    std::lock_guard<std::mutex> lock(secondary->close_mutex);
    secondary->release_close = true;
  }
  secondary->close_condition.notify_all();
  teardown.join();
  binder.join();

  CHECK(close_entered);
  CHECK(bind_finished_before_close && !rebound);
  CHECK(close_result && receiver.resources().streams == 0);
  provider.close();
  receiver.close();
}

void run_reentrant_authorizer_parent_end() {
  auto authority = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary = std::make_shared<DecoderProbe>();
  auto secondary = std::make_shared<DecoderProbe>();
  ReceiverGeneration receiver(42, std::make_shared<MemoryFrameSink>(),
      std::make_shared<MemoryFrameSink>(), authority,
      std::make_shared<TestDecoderFactory>(primary, secondary));
  CHECK(receiver.exchange_info(42));
  CHECK(receiver.setup(42, {{StreamType::Type110, 10, false, 32, 32}}));
  AuthorizedMediaProvider provider(receiver, 7, 42, *authority, true);
  CHECK(provider.bind(StreamType::Type110, 10, 1, 32, 32));
  BridgeFixture fixture(receiver, provider, *authority);
  fixture.enable_transport_adapter();
  CLHondaSetupBridgeResult result{};
  CHECK(prepare_and_commit(fixture, result) ==
        CL_HONDA_BRIDGE_TYPE111_COMMITTED);
  fixture.reentrant_result = &result;
  fixture.reenter_parent_end_from_authorize = true;

  CHECK(fixture.accept_peer() == CL_HONDA_SETUP_TRANSPORT_STALE_GENERATION);
  CHECK(fixture.reentrant_parent_end_code == CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(result.parent_ended && result.parent_end_cleanup_complete);
  CHECK(fixture.transport_adapter.transport.state ==
        CL_HONDA_SETUP_TRANSPORT_EMPTY);
  CHECK(fixture.transport_adapter.transport.listener_fd == -1 &&
        fixture.transport_adapter.transport.accepted_fd == -1);
  CHECK(fixture.last_authorized_fd >= 0 &&
        fcntl(fixture.last_authorized_fd, F_GETFD, 0) == -1 && errno == EBADF);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 11, 2)) ==
        AuthorizedMediaProvider::Result::Stale);
  CHECK(receiver.resources().streams == 1 &&
        receiver.admitted_stream(StreamType::Type110, 10, 42) &&
        !receiver.admitted_stream(StreamType::Type111, 11, 42));
  provider.close();
  receiver.close();
}

// The optional host probe supplies only a terminal event. The local fixture
// owns all synthetic state. No receiver identity, admission or media crosses.
void run_pending_parent_close(bool wait_for_close) {
  auto authority = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary = std::make_shared<DecoderProbe>();
  auto child = std::make_shared<DecoderProbe>();
  ReceiverGeneration receiver(42, std::make_shared<MemoryFrameSink>(),
      std::make_shared<MemoryFrameSink>(), authority,
      std::make_shared<TestDecoderFactory>(primary, child));
  CHECK(receiver.exchange_info(42));
  CHECK(receiver.setup(42, {{StreamType::Type110, 10, false, 32, 32}}));
  AuthorizedMediaProvider provider(receiver, 7, 42, *authority, true);
  CHECK(provider.bind(StreamType::Type110, 10, 1, 32, 32));
  CHECK(provider.enqueue(media_unit(StreamType::Type110, 10, 1)) ==
        AuthorizedMediaProvider::Result::Accepted);
  BridgeFixture fixture(receiver, provider, *authority);
  fixture.enable_transport_adapter();
  CLHondaSetupBridgeResult result{};
  CHECK(cl_honda_setup_bridge_call(&fixture.bindings, 1, &fixture,
      &fixture.request_token, &result) == CL_HONDA_BRIDGE_TYPE111_PENDING);
  const int listener = fixture.transport_adapter.transport.listener_fd;
  CHECK(listener >= 0 && receiver.resources().streams == 2);
  if (wait_for_close) {
    std::cout << "PENDING" << std::endl;
    CHECK(std::cin.get() == '?');
    CHECK(result.pending && !result.parent_ended && !result.delivery_confirmed);
    CHECK(!fixture.transport_adapter.parent_revoked && fcntl(listener, F_GETFD, 0) >= 0);
    std::cout << "STILL_PENDING" << std::endl;
    CHECK(std::cin.get() == 'C');
  }
  CHECK(cl_honda_setup_bridge_parent_ended(&result) == CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(cl_honda_setup_bridge_parent_ended(&result) == CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(fixture.parent_withdraw_calls == 1 && fixture.child_withdraw_calls == 0);
  CHECK(fcntl(listener, F_GETFD, 0) == -1 && errno == EBADF);
  CHECK(!result.pending && !result.selected_response && !result.resources_may_remain);
  CHECK(fixture.stock_response_release_calls == 1 &&
        fixture.candidate_response_release_calls == 1);
  CHECK(cl_honda_setup_bridge_complete(&result, 1) == CL_HONDA_BRIDGE_INVALID_ARGUMENT);
  CHECK(cl_honda_setup_bridge_delivery(&result, CL_HONDA_DELIVERY_SENT) ==
        CL_HONDA_BRIDGE_INVALID_ARGUMENT);
  CHECK(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  CHECK(primary->decode_count == 1 && primary->close_count == 0);
  CHECK(child->close_count == 1 && child->decode_count == 0);
  CHECK(!provider.stage_type111(42, 3, 12, 64, 64));
  CHECK(fixture.transport_adapter.parent_revoked &&
        fixture.transport_adapter.revoked_parent_generation == 42);
  CHECK(receiver.resources().streams == 1);
  provider.close();
  receiver.close();
}

void run_composed_lifecycle() {
  auto authority = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary_probe = std::make_shared<DecoderProbe>();
  auto secondary_probe = std::make_shared<DecoderProbe>();
  auto display0 = std::make_shared<MemoryFrameSink>();
  auto display1 = std::make_shared<MemoryFrameSink>();
  auto decoders = std::make_shared<TestDecoderFactory>(primary_probe,
                                                       secondary_probe);
  ReceiverGeneration receiver(42, display0, display1, authority, decoders);
  CHECK(receiver.exchange_info(42));
  CHECK(receiver.setup(42, {{StreamType::Type110, 10, false, 32, 32}}));
  AuthorizedMediaProvider provider(receiver, 7, 42, *authority, true);
  CHECK(provider.bind(StreamType::Type110, 10, 1, 32, 32));
  CHECK(provider.enqueue(media_unit(StreamType::Type110, 10, 1)) ==
        AuthorizedMediaProvider::Result::Accepted);

  BridgeFixture fixture(receiver, provider, *authority);
  fixture.enable_transport_adapter();
  CLHondaSetupBridgeResult child_result{};
  CHECK(cl_honda_setup_bridge_call(&fixture.bindings, 1, &fixture,
                                   &fixture.request_token, &child_result) ==
        CL_HONDA_BRIDGE_TYPE111_PENDING);
  CHECK(cl_honda_setup_bridge_complete(&child_result, 1) ==
        CL_HONDA_BRIDGE_PENDING_DELIVERY);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 11, 2)) ==
        AuthorizedMediaProvider::Result::Stale);
  CHECK(provider.pending() == 1);
  CHECK(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  CHECK(primary_probe->decode_count == 1);
  CHECK(secondary_probe->decode_count == 0);
  CHECK(cl_honda_setup_bridge_delivery(
            &child_result, CL_HONDA_DELIVERY_NOT_PUBLISHED) ==
        CL_HONDA_BRIDGE_DELIVERY_FAILED);
  CHECK(provider.pending() == 0);
  CHECK(receiver.resources().streams == 1);
  CHECK(receiver.admitted_stream(StreamType::Type110, 10, 42));
  CHECK(!receiver.admitted_stream(StreamType::Type111, 11, 42));
  CHECK(primary_probe->close_count == 0);
  CHECK(secondary_probe->close_count == 1);

  fixture.connection_id = 12;
  fixture.stream_generation = 3;
  CLHondaSetupBridgeResult parent_result{};
  CHECK(prepare_and_commit(fixture, parent_result) ==
        CL_HONDA_BRIDGE_TYPE111_COMMITTED);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 12, 3)) ==
        AuthorizedMediaProvider::Result::Stale);
  CHECK(fixture.accept_peer() == CL_HONDA_SETUP_TRANSPORT_OK);
  CHECK(fixture.peer_authorization_calls == 1 &&
        fixture.peer_admission_calls == 1);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 12, 3)) ==
        AuthorizedMediaProvider::Result::Accepted);
  CHECK(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  CHECK(secondary_probe->decode_count == 1);
  CHECK(!provider.withdraw_parent_type111(41));
  CHECK(receiver.admitted_stream(StreamType::Type111, 12, 42));
  CHECK(cl_native_setup_withdraw_type111(&fixture.bindings.type111_ops, 42, 2) != 0);
  CHECK(cl_native_setup_withdraw_type111(&fixture.bindings.type111_ops, 42, 3) == 0);
  CHECK(receiver.admitted_stream(StreamType::Type110, 10, 42));
  CHECK(!receiver.admitted_stream(StreamType::Type111, 12, 42));
  CHECK(provider.pending() == 0);

  // An uncertain write withdraws only the staged child. A late success for
  // that result must not enable a later stream generation on the same parent.
  fixture.connection_id = 13;
  fixture.stream_generation = 4;
  CLHondaSetupBridgeResult uncertain_result{};
  CHECK(cl_honda_setup_bridge_call(&fixture.bindings, 1, &fixture,
                                   &fixture.request_token, &uncertain_result) ==
        CL_HONDA_BRIDGE_TYPE111_PENDING);
  CHECK(cl_honda_setup_bridge_complete(&uncertain_result, 1) ==
        CL_HONDA_BRIDGE_PENDING_DELIVERY);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 13, 4)) ==
        AuthorizedMediaProvider::Result::Stale);
  CHECK(cl_honda_setup_bridge_delivery(
            &uncertain_result, CL_HONDA_DELIVERY_PARTIAL_OR_UNKNOWN) ==
        CL_HONDA_BRIDGE_DELIVERY_FAILED);
  CHECK(receiver.resources().streams == 1);
  CHECK(receiver.admitted_stream(StreamType::Type110, 10, 42));

  fixture.connection_id = 14;
  fixture.stream_generation = 5;
  CLHondaSetupBridgeResult replacement_result{};
  CHECK(cl_honda_setup_bridge_call(&fixture.bindings, 1, &fixture,
                                   &fixture.request_token, &replacement_result) ==
        CL_HONDA_BRIDGE_TYPE111_PENDING);
  CHECK(cl_honda_setup_bridge_complete(&replacement_result, 1) ==
        CL_HONDA_BRIDGE_PENDING_DELIVERY);
  CHECK(cl_honda_setup_bridge_delivery(&uncertain_result,
                                       CL_HONDA_DELIVERY_SENT) ==
        CL_HONDA_BRIDGE_INVALID_ARGUMENT);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 14, 5)) ==
        AuthorizedMediaProvider::Result::Stale);
  CHECK(cl_honda_setup_bridge_delivery(&replacement_result,
                                       CL_HONDA_DELIVERY_SENT) ==
        CL_HONDA_BRIDGE_TYPE111_COMMITTED);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 14, 5)) ==
        AuthorizedMediaProvider::Result::Stale);
  fixture.reject_next_peer = true;
  CHECK(fixture.accept_peer() == CL_HONDA_SETUP_TRANSPORT_PEER_REJECTED);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 14, 5)) ==
        AuthorizedMediaProvider::Result::Stale);
  CHECK(fixture.accept_peer() == CL_HONDA_SETUP_TRANSPORT_OK);
  CHECK(fixture.peer_authorization_calls == 3 &&
        fixture.peer_admission_calls == 2);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 14, 5)) ==
        AuthorizedMediaProvider::Result::Accepted);
  CHECK(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  CHECK(secondary_probe->decode_count == 2);
  auto pending_primary = media_unit(StreamType::Type110, 10, 1);
  auto pending_secondary = media_unit(StreamType::Type111, 14, 5);
  pending_primary.presentation_time = 200;
  pending_secondary.presentation_time = 200;
  CHECK(provider.enqueue(std::move(pending_primary)) ==
        AuthorizedMediaProvider::Result::Accepted);
  CHECK(provider.enqueue(std::move(pending_secondary)) ==
        AuthorizedMediaProvider::Result::Accepted);
  CHECK(provider.pending() == 2);
  CHECK(fixture.parent_withdraw_calls == 0);
  const int32_t withdrawals_before_parent_end = fixture.child_withdraw_calls;
  CHECK(cl_honda_setup_bridge_parent_ended(&replacement_result) ==
        CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(fixture.parent_withdraw_calls == 1);
  CHECK(fixture.child_withdraw_calls == withdrawals_before_parent_end);
  CHECK(!provider.stage_type111(42, 6, 15, 64, 64));
  CHECK(cl_honda_setup_transport_setup_accept(
            &fixture.transport_adapter, 42, 5, 0) ==
        CL_HONDA_SETUP_TRANSPORT_INVALID_STATE);
  CHECK(receiver.resources().streams == 1);
  CHECK(receiver.admitted_stream(StreamType::Type110, 10, 42));
  CHECK(!receiver.admitted_stream(StreamType::Type111, 14, 42));
  CHECK(provider.pending() == 1);
  CHECK(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  CHECK(provider.pending() == 0);
  CHECK(primary_probe->decode_count == 2);
  CHECK(secondary_probe->decode_count == 2);
  CHECK(cl_honda_setup_bridge_parent_ended(&replacement_result) ==
        CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(fixture.parent_withdraw_calls == 1);
  CHECK(fixture.child_withdraw_calls == withdrawals_before_parent_end);
  CHECK(provider.withdraw_parent_type111(42));

  // The outer parent-session owner closes the provider and receiver after the
  // bridge has withdrawn its Type111 child.
  provider.close();
  receiver.close();
  CHECK(!provider.active());
  CHECK(!provider.withdraw_parent_type111(42));
  CHECK(provider.pending() == 0);
  CHECK(receiver.resources().streams == 0);
  CHECK(receiver.state() == SessionState::Closed);
  CHECK(primary_probe->close_count == 1);
  CHECK(secondary_probe->close_count == 4);
}

void run_reentrant_commit_parent_end() {
  auto authority = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary_probe = std::make_shared<DecoderProbe>();
  auto secondary_probe = std::make_shared<DecoderProbe>();
  auto display0 = std::make_shared<MemoryFrameSink>();
  auto display1 = std::make_shared<MemoryFrameSink>();
  auto decoders = std::make_shared<TestDecoderFactory>(primary_probe,
                                                       secondary_probe);
  ReceiverGeneration receiver(42, display0, display1, authority, decoders);
  CHECK(receiver.exchange_info(42));
  CHECK(receiver.setup(42, {{StreamType::Type110, 10, false, 32, 32}}));
  AuthorizedMediaProvider provider(receiver, 7, 42, *authority, true);
  CHECK(provider.bind(StreamType::Type110, 10, 1, 32, 32));
  CHECK(provider.enqueue(media_unit(StreamType::Type110, 10, 1)) ==
        AuthorizedMediaProvider::Result::Accepted);
  CHECK(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);

  BridgeFixture fixture(receiver, provider, *authority);
  fixture.reenter_parent_end_from_commit = true;
  CLHondaSetupBridgeResult result{};
  CHECK(cl_honda_setup_bridge_call(&fixture.bindings, 1, &fixture,
                                   &fixture.request_token, &result) ==
        CL_HONDA_BRIDGE_TYPE111_PENDING);
  fixture.reentrant_result = &result;
  CHECK(cl_honda_setup_bridge_complete(&result, 1) ==
        CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(fixture.reentrant_parent_end_code == CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(result.parent_ended && result.parent_end_cleanup_complete &&
        !result.pending && !result.awaiting_delivery &&
        result.child.code == CL_NATIVE_SETUP_TYPE111_COMMITTED &&
        !result.selected_response && !result.stock_response &&
        !result.candidate_response && result.withdrawal_attempted &&
        result.withdrawal_status == 0 && !result.resources_may_remain);
  CHECK(fixture.parent_withdraw_calls == 1 && fixture.child_withdraw_calls == 0);
  CHECK(fixture.stock_response_release_calls == 1);
  CHECK(fixture.candidate_response_release_calls == 1);
  CHECK(cl_honda_setup_bridge_delivery(&result, CL_HONDA_DELIVERY_SENT) ==
        CL_HONDA_BRIDGE_INVALID_ARGUMENT);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 11, 2)) ==
        AuthorizedMediaProvider::Result::Stale);
  CHECK(receiver.resources().streams == 1);
  CHECK(receiver.admitted_stream(StreamType::Type110, 10, 42));
  CHECK(!receiver.admitted_stream(StreamType::Type111, 11, 42));
  CHECK(primary_probe->decode_count == 1);
  CHECK(primary_probe->close_count == 0);
  CHECK(secondary_probe->close_count == 1);

  provider.close();
  receiver.close();
}

void run_reentrant_rollback_parent_end() {
  auto authority = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary_probe = std::make_shared<DecoderProbe>();
  auto secondary_probe = std::make_shared<DecoderProbe>();
  auto display0 = std::make_shared<MemoryFrameSink>();
  auto display1 = std::make_shared<MemoryFrameSink>();
  auto decoders = std::make_shared<TestDecoderFactory>(primary_probe,
                                                       secondary_probe);
  ReceiverGeneration receiver(42, display0, display1, authority, decoders);
  CHECK(receiver.exchange_info(42));
  CHECK(receiver.setup(42, {{StreamType::Type110, 10, false, 32, 32}}));
  AuthorizedMediaProvider provider(receiver, 7, 42, *authority, true);
  CHECK(provider.bind(StreamType::Type110, 10, 1, 32, 32));

  BridgeFixture fixture(receiver, provider, *authority);
  fixture.fail_commit = true;
  fixture.reenter_parent_end_from_rollback = true;
  CLHondaSetupBridgeResult result{};
  CHECK(cl_honda_setup_bridge_call(&fixture.bindings, 1, &fixture,
                                   &fixture.request_token, &result) ==
        CL_HONDA_BRIDGE_TYPE111_PENDING);
  fixture.reentrant_result = &result;
  CHECK(cl_honda_setup_bridge_complete(&result, 1) ==
        CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(fixture.reentrant_parent_end_code == CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(result.parent_ended && result.parent_end_cleanup_complete &&
        !result.pending && !result.awaiting_delivery &&
        result.child.code == CL_NATIVE_SETUP_TYPE111_COMMIT_FAILED &&
        !result.selected_response && !result.stock_response &&
        !result.candidate_response && result.withdrawal_attempted &&
        result.withdrawal_status == 0 && !result.resources_may_remain);
  CHECK(fixture.parent_withdraw_calls == 1 && fixture.child_withdraw_calls == 0);
  CHECK(!provider.stage_type111(42, 3, 12, 64, 64));
  CHECK(fixture.stock_response_release_calls == 1);
  CHECK(fixture.candidate_response_release_calls == 1);
  CHECK(receiver.resources().streams == 1);
  CHECK(receiver.admitted_stream(StreamType::Type110, 10, 42));
  CHECK(!receiver.admitted_stream(StreamType::Type111, 11, 42));

  provider.close();
  receiver.close();
}

void run_reentrant_withdraw_parent_end() {
  auto authority = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary_probe = std::make_shared<DecoderProbe>();
  auto secondary_probe = std::make_shared<DecoderProbe>();
  auto display0 = std::make_shared<MemoryFrameSink>();
  auto display1 = std::make_shared<MemoryFrameSink>();
  auto decoders = std::make_shared<TestDecoderFactory>(primary_probe,
                                                       secondary_probe);
  ReceiverGeneration receiver(42, display0, display1, authority, decoders);
  CHECK(receiver.exchange_info(42));
  CHECK(receiver.setup(42, {{StreamType::Type110, 10, false, 32, 32}}));
  AuthorizedMediaProvider provider(receiver, 7, 42, *authority, true);
  CHECK(provider.bind(StreamType::Type110, 10, 1, 32, 32));

  BridgeFixture fixture(receiver, provider, *authority);
  CLHondaSetupBridgeResult result{};
  CHECK(cl_honda_setup_bridge_call(&fixture.bindings, 1, &fixture,
                                   &fixture.request_token, &result) ==
        CL_HONDA_BRIDGE_TYPE111_PENDING);
  CHECK(cl_honda_setup_bridge_complete(&result, 1) ==
        CL_HONDA_BRIDGE_PENDING_DELIVERY);
  fixture.reenter_parent_end_from_withdraw = true;
  fixture.reentrant_result = &result;
  CHECK(cl_honda_setup_bridge_delivery(
            &result, CL_HONDA_DELIVERY_PARTIAL_OR_UNKNOWN) ==
        CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(fixture.reentrant_parent_end_code == CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(result.parent_ended && result.parent_end_cleanup_complete &&
        !result.pending && !result.awaiting_delivery &&
        !result.selected_response && !result.stock_response &&
        !result.candidate_response && result.withdrawal_attempted &&
        result.withdrawal_status == 0 && !result.resources_may_remain);
  CHECK(fixture.parent_withdraw_calls == 1 && fixture.child_withdraw_calls == 1);
  CHECK(fixture.stock_response_release_calls == 1);
  CHECK(fixture.candidate_response_release_calls == 1);
  CHECK(receiver.resources().streams == 1);
  CHECK(receiver.admitted_stream(StreamType::Type110, 10, 42));
  CHECK(!receiver.admitted_stream(StreamType::Type111, 11, 42));

  provider.close();
  receiver.close();
}

void run_reentrant_enable_parent_end() {
  auto authority = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary_probe = std::make_shared<DecoderProbe>();
  auto secondary_probe = std::make_shared<DecoderProbe>();
  auto display0 = std::make_shared<MemoryFrameSink>();
  auto display1 = std::make_shared<MemoryFrameSink>();
  auto decoders = std::make_shared<TestDecoderFactory>(primary_probe,
                                                       secondary_probe);
  ReceiverGeneration receiver(42, display0, display1, authority, decoders);
  CHECK(receiver.exchange_info(42));
  CHECK(receiver.setup(42, {{StreamType::Type110, 10, false, 32, 32}}));
  AuthorizedMediaProvider provider(receiver, 7, 42, *authority, true);
  CHECK(provider.bind(StreamType::Type110, 10, 1, 32, 32));
  CHECK(provider.enqueue(media_unit(StreamType::Type110, 10, 1)) ==
        AuthorizedMediaProvider::Result::Accepted);
  CHECK(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);

  BridgeFixture fixture(receiver, provider, *authority);
  CLHondaSetupBridgeResult result{};
  CHECK(cl_honda_setup_bridge_call(&fixture.bindings, 1, &fixture,
                                   &fixture.request_token, &result) ==
        CL_HONDA_BRIDGE_TYPE111_PENDING);
  CHECK(cl_honda_setup_bridge_complete(&result, 1) ==
        CL_HONDA_BRIDGE_PENDING_DELIVERY);
  fixture.reentrant_result = &result;

  CHECK(cl_honda_setup_bridge_delivery(&result, CL_HONDA_DELIVERY_SENT) ==
        CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(fixture.reentrant_parent_end_code == CL_HONDA_BRIDGE_PARENT_ENDED);
  CHECK(result.parent_ended && !result.awaiting_delivery &&
        !result.delivery_in_progress && !result.delivery_confirmed &&
        !result.selected_response && !result.stock_response &&
        !result.candidate_response && result.withdrawal_attempted &&
        result.withdrawal_status == 0 && !result.resources_may_remain);
  CHECK(cl_honda_setup_bridge_delivery(&result, CL_HONDA_DELIVERY_SENT) ==
        CL_HONDA_BRIDGE_INVALID_ARGUMENT);
  CHECK(fixture.parent_withdraw_calls == 1 && fixture.child_withdraw_calls == 0);
  CHECK(fixture.stock_response_release_calls == 1);
  CHECK(fixture.candidate_response_release_calls == 1);
  CHECK(provider.enqueue(media_unit(StreamType::Type111, 11, 2)) ==
        AuthorizedMediaProvider::Result::Stale);
  CHECK(receiver.resources().streams == 1);
  CHECK(provider.active());
  CHECK(receiver.admitted_stream(StreamType::Type110, 10, 42));
  CHECK(!receiver.admitted_stream(StreamType::Type111, 11, 42));
  CHECK(primary_probe->decode_count == 1);
  CHECK(primary_probe->close_count == 0);
  CHECK(secondary_probe->close_count == 1);

  provider.close();
  receiver.close();
  CHECK(receiver.resources().streams == 0);
}

}  // namespace

int main(int argc, char** argv) {
  try {
    if (argc == 2 && std::string(argv[1]) == "--wait-for-close") {
      run_pending_parent_close(true);
      std::cout << "REVOKED" << std::endl;
      return 0;
    }
    CHECK(argc == 1);
    run_pending_parent_close(false);
    run_composed_lifecycle();
    run_external_primary();
    run_reentrant_decoder_creation();
    run_bind_during_secondary_teardown();
    run_reentrant_authorizer_parent_end();
    run_reentrant_commit_parent_end();
    run_reentrant_rollback_parent_end();
    run_reentrant_withdraw_parent_end();
    run_reentrant_enable_parent_end();
    std::cout << "honda_setup_provider_integration_test PASS\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << "\n";
    return 1;
  }
}
