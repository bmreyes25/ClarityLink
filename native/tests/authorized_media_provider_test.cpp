#include "claritylink/authorized_media_provider.hpp"
#include <memory>
#include <stdexcept>
#include <iostream>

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
  check(receiver.setup(42, {{StreamType::Type110, 10}, {StreamType::Type111, 11}}));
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
  check(receiver.setup(42, {{StreamType::Type111, 12}}));
  check(provider.bind(StreamType::Type111,12,2,64,64));
  auto delayed=unit(StreamType::Type111,11,1);
  check(provider.enqueue(std::move(delayed)) == AuthorizedMediaProvider::Result::Stale);
  check(provider.enqueue(unit(StreamType::Type111,12,2)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  check(provider.enqueue(unit(StreamType::Type110, 10, 1)) == AuthorizedMediaProvider::Result::Accepted);
  check(provider.drain_one() == AuthorizedMediaProvider::Result::Accepted);
  provider.close(); receiver.close();
  check(provider.pending() == 0 && provider.retained_bytes() == 0);
  check(receiver.resources().streams == 0 && a->closed >= 1 && b->closed >= 1);
  std::cout << "authorized_media_provider_test PASS\n";
}
