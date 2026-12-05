#pragma once

#include "claritylink/receiver.hpp"
#include <deque>
#include <mutex>

namespace claritylink {

// A bounded, owned handoff to the existing receiver. The receiver must outlive
// this object. Only the explicit
// synthetic laboratory authority can currently open this boundary. A future
// genuine provider must supply a separately reviewed production capability.
class AuthorizedMediaProvider final {
 public:
  struct Unit {
    uint64_t session_id;
    uint64_t session_generation;
    uint64_t stream_generation;
    StreamType type;
    uint16_t connection_id;
    uint64_t presentation_time;
    uint32_t width;
    uint32_t height;
    std::vector<uint8_t> codec_configuration;
    std::vector<uint8_t> access_unit;
  };
  enum class Result { Accepted, Unauthorized, Stale, Invalid, Backpressure, Failed };

  AuthorizedMediaProvider(ReceiverGeneration& receiver, uint64_t session_id,
                          uint64_t session_generation,
                          const AuthenticationAuthority& authority,
                          bool synthetic_lab_mode);
  bool bind(StreamType type, uint16_t connection_id, uint64_t stream_generation,
            uint32_t width, uint32_t height);
  Result enqueue(Unit unit);
  Result drain_one();
  bool end_stream(StreamType type, uint64_t stream_generation, uint64_t timestamp);
  void close() noexcept;
  size_t pending() const noexcept { return queue_.size(); }
  size_t retained_bytes() const noexcept { return retained_bytes_; }
  bool active() const noexcept { return authorized_ && !closed_; }

 private:
  struct Binding { uint16_t id = 0; uint64_t generation = 0; uint32_t width = 0, height = 0; bool ended = false; };
  Binding& binding(StreamType type) noexcept;
  ReceiverGeneration& receiver_;
  mutable std::mutex mutex_;
  uint64_t session_id_;
  uint64_t generation_;
  bool authorized_;
  bool closed_ = false;
  Binding primary_, secondary_;
  std::deque<Unit> queue_;
  size_t retained_bytes_ = 0;
};
}  // namespace claritylink
