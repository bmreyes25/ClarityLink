#include "claritylink/authorized_media_provider.hpp"
#include <memory>
#include <stdexcept>
#include <iostream>
#include <atomic>
#include <chrono>
#include <thread>

using namespace claritylink;
namespace {
#define check(ok) do { if (!(ok)) throw std::runtime_error("provider assertion failed line " + std::to_string(__LINE__)); } while (0)
struct Probe { int inputs = 0; int closed = 0; bool fail = false; };
class Decoder final : public EncodedVideoDecoder {
 public:
  explicit Decoder(std::shared_ptr<Probe> p) : probe(std::move(p)) {}
  int decode(const std::vector<uint8_t>& bytes, uint64_t, uint64_t) noexcept override {
    ++probe->inputs; return probe->fail || bytes.empty() ? -1 : 1;
  }
  int signal_end_of_stream(uint64_t, uint64_t) noexcept override { return 0; }
  void close() noexcept override { ++probe->closed; }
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
}
int main() {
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
  b->fail = true;
  check(provider.enqueue(unit(StreamType::Type111, 11, 1)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Failed);
  check(receiver.resources().streams == 1);
  b->fail = false;
  check(receiver.setup(42, {{StreamType::Type111, 12, false, 64, 64}}));
  check(provider.bind(StreamType::Type111,12,2,64,64));
  auto delayed=unit(StreamType::Type111,11,1);
  check(provider.enqueue(std::move(delayed)) == AuthorizedMediaProvider::Result::Stale);
  check(provider.enqueue(unit(StreamType::Type111,12,2)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  // A controlled receiver teardown/re-SETUP is the only path that can change
  // the negotiated format; old dimensions and stream generations stay stale.
  receiver.close_stream(StreamType::Type111);
  check(receiver.setup(42, {{StreamType::Type111, 13, false, 128, 72}}));
  check(!provider.bind(StreamType::Type111,13,3,64,64));
  check(provider.bind(StreamType::Type111,13,3,128,72));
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
