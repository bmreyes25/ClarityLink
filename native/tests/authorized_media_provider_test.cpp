#include "claritylink/authorized_media_provider.hpp"
#include <memory>
#include <stdexcept>
#include <iostream>
#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

using namespace claritylink;
namespace {
#define check(ok) do { if (!(ok)) throw std::runtime_error("provider assertion failed line " + std::to_string(__LINE__)); } while (0)
struct Probe {
  std::atomic<bool> observe_close{false}, entered_close{false}, observed_queue{false};
  bool close_timed_out = false;
  int inputs = 0;
  int closed = 0;
  int configurations = 0;
  bool fail = false;
  uint32_t width = 0, height = 0;
  uint64_t stream_generation = 0;
  std::vector<uint8_t> codec_configuration;
  std::vector<uint8_t> last_access_unit;
  std::vector<uint64_t> timestamps;
};
class Decoder final : public EncodedVideoDecoder {
 public:
  explicit Decoder(std::shared_ptr<Probe> p) : probe(std::move(p)) {}
  bool configure_stream(const std::vector<uint8_t>& config, uint32_t w,
                        uint32_t h, uint64_t stream_generation) noexcept override {
    if (config.empty() || !w || !h || !stream_generation) return false;
    ++probe->configurations; probe->codec_configuration = config;
    probe->width = w; probe->height = h;
    probe->stream_generation = stream_generation;
    return true;
  }
  int decode(const std::vector<uint8_t>& bytes, uint64_t, uint64_t timestamp) noexcept override {
    ++probe->inputs;
    probe->last_access_unit = bytes;
    probe->timestamps.push_back(timestamp);
    return probe->fail || bytes.empty() ? -1 : 1;
  }
  int signal_end_of_stream(uint64_t, uint64_t) noexcept override { return 0; }
  void close() noexcept override {
    ++probe->closed;
    if (!probe->observe_close) return;
    probe->entered_close = true;
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (!probe->observed_queue && std::chrono::steady_clock::now() < until)
      std::this_thread::yield();
    probe->close_timed_out = !probe->observed_queue;
  }
  std::shared_ptr<Probe> probe;
};
class Factory final : public EncodedVideoDecoderFactory {
 public:
  Factory(std::shared_ptr<Probe> a, std::shared_ptr<Probe> b) : primary(a), secondary(b) {}
  std::unique_ptr<EncodedVideoDecoder> create(StreamType type, uint64_t) override {
    return std::make_unique<Decoder>(type == StreamType::Type110 ? primary : secondary);
  }
  std::shared_ptr<Probe> primary, secondary;
};
AuthorizedMediaProvider::Unit unit(StreamType type, uint16_t id, uint64_t stream_generation) {
  return {7, 42, stream_generation, type, id, 123, type == StreamType::Type110 ? 32U : 64U, type == StreamType::Type110 ? 32U : 64U, {0,0,0,1,0x67}, {0,0,0,1,0x65}};
}

void activate_type111(AuthorizedMediaProvider& provider,
                      uint64_t stream_generation) {
  check(provider.enable_stream(StreamType::Type111, 42, stream_generation));
  check(provider.confirm_peer_authorized(42, stream_generation));
}

void reproduce_type111_saturation(bool byte_limit) {
  constexpr size_t max_unit = 2U * 1024U * 1024U;
  auto auth = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary = std::make_shared<Probe>(), secondary = std::make_shared<Probe>();
  auto d0 = std::make_shared<MemoryFrameSink>(), d1 = std::make_shared<MemoryFrameSink>();
  ReceiverGeneration receiver(42, d0, d1, auth, std::make_shared<Factory>(primary, secondary));
  check(receiver.exchange_info(42));
  check(receiver.setup(42, {{StreamType::Type110, 10, false, 32, 32},
                            {StreamType::Type111, 11, false, 64, 64}}));
  AuthorizedMediaProvider provider(receiver, 7, 42, *auth, true);
  check(provider.bind(StreamType::Type110, 10, 1, 32, 32));
  check(provider.bind(StreamType::Type111, 11, 1, 64, 64));
  check(provider.enable_stream(StreamType::Type111, 42, 1));
  check(provider.enqueue(unit(StreamType::Type111, 11, 1)) ==
        AuthorizedMediaProvider::Result::Stale);
  check(provider.confirm_peer_authorized(42, 1));

  const size_t auxiliary_units = byte_limit ? 1U : 7U;
  for (size_t i = 0; i < auxiliary_units; ++i) {
    auto item = unit(StreamType::Type111, 11, 1);
    if (byte_limit)
      item.access_unit.resize(max_unit - item.codec_configuration.size(), 0x65);
    check(provider.enqueue(std::move(item)) == AuthorizedMediaProvider::Result::Accepted);
  }
  check(provider.enqueue(unit(StreamType::Type111, 11, 1)) ==
        AuthorizedMediaProvider::Result::Backpressure);
  check(provider.pending() == auxiliary_units);

  auto primary_item = unit(StreamType::Type110, 10, 1);
  if (byte_limit)
    primary_item.access_unit.resize(max_unit - primary_item.codec_configuration.size(), 0x65);
  const bool primary_admitted =
      provider.enqueue(primary_item) == AuthorizedMediaProvider::Result::Accepted;
  check(primary_admitted); // Type111 alone must leave this slot/byte headroom available.

  check(provider.close_stream(StreamType::Type111, 1));
  check(provider.pending() == 1); // Child cleanup preserves queued Type110.
  check(receiver.resources().streams == 1 &&
        receiver.admitted_stream(StreamType::Type110, 10, 42) &&
        !receiver.admitted_stream(StreamType::Type111, 11, 42));
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  check(primary->inputs == 1 && provider.pending() == 0);

  check(receiver.setup(42, {{StreamType::Type111, 12, false, 64, 64}}));
  check(provider.bind(StreamType::Type111, 12, 2, 64, 64));
  activate_type111(provider, 2);
  check(provider.enqueue(unit(StreamType::Type111, 12, 2)) ==
        AuthorizedMediaProvider::Result::Accepted);
  check(provider.pending() == 1);
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  check(primary->inputs == 1 && secondary->inputs == 1 &&
        primary->configurations == 1 && secondary->configurations == 2 &&
        primary->codec_configuration == unit(StreamType::Type110, 10, 1).codec_configuration &&
        primary->last_access_unit == primary_item.access_unit &&
        primary->width == 32 && primary->height == 32 &&
        secondary->stream_generation == 2 && secondary->width == 64 &&
        secondary->height == 64);
  check(receiver.admitted_stream(StreamType::Type110, 10, 42) &&
        receiver.admitted_stream(StreamType::Type111, 12, 42));
  provider.close();
  receiver.close();
}
}

void reproduce_failed_secondary_queue_cleanup() {
  auto auth = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary = std::make_shared<Probe>(), secondary = std::make_shared<Probe>();
  auto d0 = std::make_shared<MemoryFrameSink>(), d1 = std::make_shared<MemoryFrameSink>();
  ReceiverGeneration receiver(42, d0, d1, auth,
                              std::make_shared<Factory>(primary, secondary));
  check(receiver.exchange_info(42));
  check(receiver.setup(42, {{StreamType::Type110, 20, false, 32, 32},
                            {StreamType::Type111, 21, false, 64, 64}}));
  AuthorizedMediaProvider provider(receiver, 7, 42, *auth, true);
  check(provider.bind(StreamType::Type110, 20, 1, 32, 32));
  check(provider.bind(StreamType::Type111, 21, 1, 64, 64));
  activate_type111(provider, 1);

  auto failed_child = unit(StreamType::Type111, 21, 1);
  failed_child.presentation_time = 10;
  auto primary_first = unit(StreamType::Type110, 20, 1);
  primary_first.presentation_time = 11;
  auto queued_child = unit(StreamType::Type111, 21, 1);
  queued_child.presentation_time = 12;
  auto primary_second = unit(StreamType::Type110, 20, 1);
  primary_second.presentation_time = 13;
  check(provider.enqueue(std::move(failed_child)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.enqueue(std::move(primary_first)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.enqueue(std::move(queued_child)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.enqueue(std::move(primary_second)) == AuthorizedMediaProvider::Result::Accepted);

  secondary->fail = true;
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Failed);
  check(provider.pending() == 2);
  check(provider.retained_bytes() ==
        2 * (unit(StreamType::Type110, 20, 1).codec_configuration.size() +
             unit(StreamType::Type110, 20, 1).access_unit.size()));
  check(receiver.resources().streams == 1 &&
        receiver.admitted_stream(StreamType::Type110, 20, 42) &&
        !receiver.admitted_stream(StreamType::Type111, 21, 42));
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  check(provider.pending() == 0 && provider.retained_bytes() == 0);
  check(primary->inputs == 2 && primary->timestamps == std::vector<uint64_t>({11, 13}));
  check(secondary->inputs == 1);

  secondary->fail = false;
  check(receiver.setup(42, {{StreamType::Type111, 22, false, 64, 64}}));
  check(provider.bind(StreamType::Type111, 22, 2, 64, 64));
  activate_type111(provider, 2);
  check(provider.enqueue(unit(StreamType::Type111, 21, 1)) ==
        AuthorizedMediaProvider::Result::Stale);
  check(provider.enqueue(unit(StreamType::Type111, 22, 2)) ==
        AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  check(secondary->inputs == 2 && receiver.admitted_stream(StreamType::Type110, 20, 42) &&
        receiver.admitted_stream(StreamType::Type111, 22, 42));
  provider.close();
  receiver.close();
}

void reproduce_failed_stage_preserves_existing_secondary() {
  auto auth = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto primary = std::make_shared<Probe>(), secondary = std::make_shared<Probe>();
  auto d0 = std::make_shared<MemoryFrameSink>(), d1 = std::make_shared<MemoryFrameSink>();
  ReceiverGeneration receiver(42, d0, d1, auth,
                              std::make_shared<Factory>(primary, secondary));
  check(receiver.exchange_info(42));
  check(receiver.setup(42, {{StreamType::Type111, 21, false, 64, 64}}));
  AuthorizedMediaProvider provider(receiver, 7, 42, *auth, true);

  // A second stage must fail without closing the receiver-owned stream it did
  // not create. This covers setup failure due to an already admitted child.
  check(!provider.stage_type111(42, 1, 22, 64, 64));
  check(receiver.resources().streams == 1 &&
        receiver.admitted_stream(StreamType::Type111, 21, 42));
  provider.close();
  receiver.close();
}

int main() {
  reproduce_type111_saturation(false);
  reproduce_type111_saturation(true);
  reproduce_failed_secondary_queue_cleanup();
  reproduce_failed_stage_preserves_existing_secondary();
  auto auth = std::make_shared<SyntheticTestAuthenticationAuthority>();
  auto a = std::make_shared<Probe>(), b = std::make_shared<Probe>();
  auto d0 = std::make_shared<MemoryFrameSink>(), d1 = std::make_shared<MemoryFrameSink>();
  ReceiverGeneration receiver(42, d0, d1, auth, std::make_shared<Factory>(a, b));
  check(receiver.exchange_info(42));
  check(!receiver.setup(42, {{StreamType::Type110, 9, false, 32, 0}}));
  check(!receiver.setup(42, {{StreamType::Type110, 9, false, 4097, 32}}));
  check(receiver.setup(42, {{StreamType::Type110, 10, false, 32, 32},
                            {StreamType::Type111, 11, false, 64, 64}}));
  uint32_t negotiated_width=0, negotiated_height=0;
  check(receiver.admitted_stream_format(StreamType::Type110,10,42,
      negotiated_width,negotiated_height) && negotiated_width==32 && negotiated_height==32);
  check(!receiver.admitted_stream_format(StreamType::Type110,99,42,
      negotiated_width,negotiated_height));
  AuthorizedMediaProvider denied(receiver, 7, 42, *auth, false);
  check(!denied.bind(StreamType::Type110, 10, 1,32,32));
  check(denied.enqueue(unit(StreamType::Type110, 10, 1)) == AuthorizedMediaProvider::Result::Unauthorized);
  auto noauth = std::make_shared<UnavailableAuthenticationAuthority>();
  AuthorizedMediaProvider counterfeit(receiver, 7, 42, *noauth, true);
  check(!counterfeit.bind(StreamType::Type110, 10, 1,32,32));
  ReceiverGeneration production(43, d0, d1, noauth, std::make_shared<Factory>(a, b));
  AuthorizedMediaProvider synthetic_on_production(production, 7, 43, *auth, true);
  check(!synthetic_on_production.bind(StreamType::Type110, 10, 1,32,32));
  AuthorizedMediaProvider provider(receiver, 7, 42, *auth, true);
  check(!provider.bind(StreamType::Type110, 99, 1,32,32));
  check(!provider.bind(StreamType::Type110, 10, 1,64,32));
  check(!provider.bind(StreamType::Type111, 11, 1,64,32));
  check(provider.bind(StreamType::Type110, 10, 1,32,32));
  check(provider.bind(StreamType::Type111, 11, 1,64,64));
  check(provider.enqueue(unit(StreamType::Type111, 11, 1)) == AuthorizedMediaProvider::Result::Stale);
  activate_type111(provider, 1);
  check(provider.enqueue(unit(StreamType::Type110, 10, 0)) == AuthorizedMediaProvider::Result::Stale);
  auto bad_session = unit(StreamType::Type110, 10, 1); bad_session.session_generation = 41;
  check(provider.enqueue(std::move(bad_session)) == AuthorizedMediaProvider::Result::Stale);
  auto changed_format=unit(StreamType::Type110,10,1); changed_format.width=64;
  check(provider.enqueue(std::move(changed_format)) == AuthorizedMediaProvider::Result::Invalid);
  for (int i = 0; i < 8; ++i)
    check(provider.enqueue(unit(StreamType::Type110, 10, 1)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.enqueue(unit(StreamType::Type110, 10, 1)) == AuthorizedMediaProvider::Result::Backpressure);
  for (int i = 0; i < 8; ++i) check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  check(a->inputs == 8 && provider.retained_bytes() == 0);
  auto changed_primary_config = unit(StreamType::Type110, 10, 1);
  changed_primary_config.codec_configuration = {0,0,0,1,0x68};
  check(provider.enqueue(std::move(changed_primary_config)) ==
        AuthorizedMediaProvider::Result::Invalid);
  b->fail = true;
  check(provider.enqueue(unit(StreamType::Type111, 11, 1)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Failed);
  check(receiver.resources().streams == 1);
  b->fail = false;
  check(receiver.setup(42, {{StreamType::Type111, 12, false, 64, 64}}));
  check(provider.bind(StreamType::Type111,12,2,64,64));
  activate_type111(provider, 2);
  auto delayed=unit(StreamType::Type111,11,1);
  check(provider.enqueue(std::move(delayed)) == AuthorizedMediaProvider::Result::Stale);
  check(provider.enqueue(unit(StreamType::Type111,12,2)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  // Decoder teardown can wait on a queue observer. It must see only primary work.
  check(provider.enqueue(unit(StreamType::Type111,12,2)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.enqueue(unit(StreamType::Type110,10,1)) == AuthorizedMediaProvider::Result::Accepted);
  b->observe_close = true;
  size_t pending_during_close = 0;
  std::thread queue_observer([&] {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (!b->entered_close && std::chrono::steady_clock::now() < until)
      std::this_thread::yield();
    if (!b->entered_close) return;
    pending_during_close = provider.pending();
    b->observed_queue = true;
  });
  auto changed_secondary_config = unit(StreamType::Type111,12,2);
  changed_secondary_config.codec_configuration = {0,0,0,1,0x68};
  check(provider.enqueue(std::move(changed_secondary_config)) ==
        AuthorizedMediaProvider::Result::Invalid);
  queue_observer.join();
  b->observe_close = false;
  check(b->observed_queue && !b->close_timed_out && pending_during_close == 1);
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  check(provider.retained_bytes() == 0);
  check(receiver.resources().streams == 1 &&
        receiver.admitted_stream(StreamType::Type110, 10, 42) &&
        !receiver.admitted_stream(StreamType::Type111, 12, 42));
  // A controlled receiver teardown/re-SETUP is the only path that can change
  // the negotiated format; old dimensions and stream generations stay stale.
  receiver.close_stream(StreamType::Type111);
  check(receiver.setup(42, {{StreamType::Type111, 13, false, 128, 72}}));
  check(!provider.bind(StreamType::Type111,13,3,64,64));
  check(provider.bind(StreamType::Type111,13,3,128,72));
  activate_type111(provider, 3);
  auto old_format = unit(StreamType::Type111,13,3); old_format.width=64; old_format.height=64;
  check(provider.enqueue(std::move(old_format)) == AuthorizedMediaProvider::Result::Invalid);
  check(provider.enqueue(unit(StreamType::Type111,12,2)) == AuthorizedMediaProvider::Result::Stale);
  auto transitioned = unit(StreamType::Type111,13,3); transitioned.width=128; transitioned.height=72;
  check(provider.enqueue(std::move(transitioned)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  for (int i=0;i<3;++i)
    check(provider.enqueue(unit(StreamType::Type110,10,1)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.pending()==3 && provider.retained_bytes()>0);
  receiver.close_stream(StreamType::Type111);
  check(receiver.setup(42, {{StreamType::Type111, 14, false, 192, 108}}));
  check(provider.bind(StreamType::Type111,14,4,192,108));
  activate_type111(provider, 4);
  check(provider.pending()==3); // Rebinding one stream never drops primary ownership.
  for (int i=0;i<3;++i) check(provider.drain_one()==AuthorizedMediaProvider::Result::Accepted);
  auto after_second_restart=unit(StreamType::Type111,14,4);
  after_second_restart.width=192; after_second_restart.height=108;
  check(provider.enqueue(std::move(after_second_restart))==AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one()==AuthorizedMediaProvider::Result::Accepted);
  check(provider.enqueue(unit(StreamType::Type110, 10, 1)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  for (int i=0;i<2;++i)
    check(provider.enqueue(unit(StreamType::Type110,10,1))==AuthorizedMediaProvider::Result::Accepted);
  auto queued_secondary=unit(StreamType::Type111,14,4);
  queued_secondary.width=192; queued_secondary.height=108;
  check(provider.enqueue(std::move(queued_secondary))==AuthorizedMediaProvider::Result::Accepted);
  check(provider.pending()==3);
  check(provider.close_stream(StreamType::Type111,4));
  check(provider.pending()==2); // Secondary queue ownership is discarded; primary remains queued.
  check(receiver.resources().streams==1 &&
        receiver.admitted_stream(StreamType::Type110,10,42) &&
        !receiver.admitted_stream(StreamType::Type111,14,42));
  check(provider.enqueue(unit(StreamType::Type111,14,4))==AuthorizedMediaProvider::Result::Stale);
  check(!provider.close_stream(StreamType::Type111,4));
  check(provider.enqueue(unit(StreamType::Type110,10,1))==AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one()==AuthorizedMediaProvider::Result::Accepted);
  for (int i=0;i<2;++i) check(provider.drain_one()==AuthorizedMediaProvider::Result::Accepted);
  check(receiver.setup(42,{{StreamType::Type111,15,false,192,108}}));
  check(provider.bind(StreamType::Type111,15,5,192,108));
  activate_type111(provider, 5);
  auto rebound_secondary=unit(StreamType::Type111,15,5);
  rebound_secondary.width=192; rebound_secondary.height=108;
  check(provider.enqueue(std::move(rebound_secondary))==AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one()==AuthorizedMediaProvider::Result::Accepted);
  // A stale withdrawal callback must not retire the newer Type111 binding or
  // affect Type110 continuity while the current stream is active.
  check(!provider.close_stream(StreamType::Type111,4));
  check(receiver.resources().streams==2 &&
        receiver.admitted_stream(StreamType::Type110,10,42) &&
        receiver.admitted_stream(StreamType::Type111,15,42));
  check(provider.enqueue(unit(StreamType::Type110,10,1))==AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one()==AuthorizedMediaProvider::Result::Accepted);
  check(provider.end_stream(StreamType::Type111,5,456));
  check(provider.close_stream(StreamType::Type111,5));
  check(receiver.resources().streams==1 && receiver.admitted_stream(StreamType::Type110,10,42));
  provider.close(); receiver.close();
  check(provider.pending() == 0 && provider.retained_bytes() == 0);
  check(receiver.resources().streams == 0 && a->closed >= 1 && b->closed >= 1);

  // Exercise provider observation, ingress, and teardown concurrently. JNI
  // serializes these operations at its receiver-bound registry; the provider
  // also protects its own queue/getters for direct platform callers.
  auto c = std::make_shared<Probe>(), d = std::make_shared<Probe>();
  ReceiverGeneration concurrent(44,d0,d1,auth,std::make_shared<Factory>(c,d));
  check(concurrent.exchange_info(44));
  check(concurrent.setup(44,{{StreamType::Type110,20,false,32,32}}));
  AuthorizedMediaProvider concurrent_provider(concurrent,8,44,*auth,true);
  check(concurrent_provider.bind(StreamType::Type110,20,1,32,32));
  std::atomic<bool> begin{false};
  std::thread producer([&] {
    while(!begin.load()) std::this_thread::yield();
    for(uint64_t i=1;i<=5000 && concurrent_provider.active();++i) {
      auto item=unit(StreamType::Type110,20,1); item.presentation_time=i;
      const auto result=concurrent_provider.enqueue(std::move(item));
      if(result==AuthorizedMediaProvider::Result::Accepted)
        concurrent_provider.drain_one();
      else if(result==AuthorizedMediaProvider::Result::Unauthorized) break;
    }
  });
  std::thread observer([&] {
    while(!begin.load()) std::this_thread::yield();
    for(int i=0;i<5000;++i) {
      (void)concurrent_provider.pending();
      (void)concurrent_provider.retained_bytes();
      (void)concurrent_provider.active();
    }
  });
  std::thread teardown([&] {
    while(!begin.load()) std::this_thread::yield();
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    concurrent.close();
    concurrent_provider.close();
  });
  begin.store(true);
  producer.join(); observer.join(); teardown.join();
  check(!concurrent_provider.active() && concurrent_provider.pending()==0 &&
        concurrent_provider.retained_bytes()==0 && concurrent.resources().streams==0);
  std::cout << "authorized_media_provider_test PASS\n";
}
