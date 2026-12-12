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
  // Serialized SETUP prepare for a receiver-owned primary. The caller owns
  // exclusive secondary lifecycle control and must not reenter from decoder
  // creation. Roll back via close_stream, enable only on confirmed delivery.
  // The connection ID is a local handle, never a truncated wire identity.
  bool stage_type111(uint64_t parent_generation, uint64_t stream_generation,
                     uint16_t connection_id, uint32_t width, uint32_t height);
  // Enables a staged Type111 binding only after its SETUP response has been
  // confirmed delivered to the same parent and stream generation.
  bool enable_stream(StreamType type, uint64_t parent_generation,
                     uint64_t stream_generation);
  Result enqueue(Unit unit);
  Result drain_one();
  bool end_stream(StreamType type, uint64_t stream_generation, uint64_t timestamp);
  // Retires one admitted stream while preserving the other stream and the
  // provider session. The stream generation is retained so a later binding
  // must advance monotonically.
  bool close_stream(StreamType type, uint64_t stream_generation);
  // Parent-session teardown owns only the Type111 child here. A matching
  // parent generation retires that child idempotently while preserving the
  // provider and Type110; a stale parent generation has no effect.
  bool withdraw_parent_type111(uint64_t parent_generation);
  void close() noexcept;
  size_t pending() const noexcept;
  size_t retained_bytes() const noexcept;
  bool active() const noexcept;
#if defined(CLARITYLINK_TEST_DIAGNOSTICS)
  uint64_t test_identity() const noexcept { return identity_; }
#endif

 private:
  struct Binding {
    uint16_t id = 0;
    uint64_t generation = 0;
    uint32_t width = 0, height = 0;
    bool ended = false;
    bool media_enabled = false;
    // The first admitted unit pins the stream's codec configuration. Later
    // units must carry the same configuration until this binding is retired.
    std::vector<uint8_t> codec_configuration;
  };
  Binding& binding(StreamType type) noexcept;
  bool close_stream_locked(StreamType type, uint64_t stream_generation,
                           bool idempotent);
  ReceiverGeneration& receiver_;
  mutable std::mutex mutex_;
  uint64_t session_id_;
  uint64_t generation_;
#if defined(CLARITYLINK_TEST_DIAGNOSTICS)
  uint64_t identity_;
#endif
  bool authorized_;
  bool closed_ = false;
  bool parent_ended_ = false;
  Binding primary_, secondary_;
  std::deque<Unit> queue_;
  size_t retained_bytes_ = 0;
};
}  // namespace claritylink
