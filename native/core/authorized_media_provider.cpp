#include "claritylink/authorized_media_provider.hpp"
#include <atomic>
#include <utility>

namespace claritylink {
namespace {
constexpr size_t kMaxUnit = 2U * 1024U * 1024U;
constexpr size_t kMaxQueue = 8;
constexpr size_t kMaxRetained = 4U * 1024U * 1024U;
// A Type111 burst must leave one queue slot and one maximum Type110 unit free.
constexpr size_t kPrimaryQueueReserve = 1;
constexpr size_t kPrimaryByteReserve = kMaxUnit;
#if defined(CLARITYLINK_TEST_DIAGNOSTICS)
std::atomic<uint64_t> next_test_identity{1};
#endif
void append_u64(std::vector<uint8_t>& out, uint64_t value) {
  for (int i = 56; i >= 0; i -= 8) out.push_back(static_cast<uint8_t>(value >> i));
}
}

AuthorizedMediaProvider::AuthorizedMediaProvider(ReceiverGeneration& receiver,
    uint64_t session_id, uint64_t session_generation,
    const AuthenticationAuthority& authority, bool synthetic_lab_mode)
    : receiver_(receiver), session_id_(session_id), generation_(session_generation),
#if defined(CLARITYLINK_TEST_DIAGNOSTICS)
      identity_(next_test_identity.fetch_add(1)),
#endif
      authorized_(synthetic_lab_mode && authority.synthetic_test_authority() &&
          receiver.synthetic_test_mode() &&
          session_id != 0 && session_generation == receiver.generation() &&
          receiver.state() != SessionState::Idle && receiver.state() != SessionState::Closed) {}

AuthorizedMediaProvider::Binding& AuthorizedMediaProvider::binding(StreamType type) noexcept {
  return type == StreamType::Type110 ? primary_ : secondary_;
}

bool AuthorizedMediaProvider::stage_type111(uint64_t parent, uint64_t child,
                                             uint16_t id, uint32_t width,
                                             uint32_t height) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (closed_ || !authorized_ || parent_ended_ || parent != generation_ ||
      secondary_.id || child <= secondary_.generation || !id || id == primary_.id ||
      !width || !height || width > 4096 || height > 4096) return false;
  // No separate Type110 admission or synthetic primary is required here.
  if (!receiver_.setup(parent, {{StreamType::Type111, id, false, width, height}}))
    return false;
  secondary_ = {id, child, width, height, false, false, {}};
  return true;
}

bool AuthorizedMediaProvider::bind(StreamType type, uint16_t id, uint64_t stream_generation,
                                   uint32_t width, uint32_t height) {
  std::lock_guard<std::mutex> lock(mutex_);
  if ((parent_ended_ && type == StreamType::Type111) ||
      closed_ || !authorized_ || !id || !stream_generation || !width || !height || width > 4096 || height > 4096 ||
      (type != StreamType::Type110 && type != StreamType::Type111)) return false;
  Binding& b = binding(type);
  uint32_t negotiated_width = 0, negotiated_height = 0;
  if (!receiver_.admitted_stream_format(type, id, generation_, negotiated_width,
                                        negotiated_height) ||
      width != negotiated_width || height != negotiated_height) return false;
  if (b.id && !b.ended && receiver_.admitted_stream(type, b.id, generation_)) return false;
  if (stream_generation <= b.generation) return false;
  if ((type == StreamType::Type110 ? secondary_ : primary_).id == id) return false;
  if (b.id) {
    for (auto it = queue_.begin(); it != queue_.end();) {
      if (it->type == type) {
        retained_bytes_ -= it->access_unit.size() + it->codec_configuration.size();
        it = queue_.erase(it);
      } else ++it;
    }
  }
  b = {id, stream_generation, width, height, false,
       type == StreamType::Type110, {}};
  return true;
}

bool AuthorizedMediaProvider::enable_stream(StreamType type,
                                             uint64_t parent_generation,
                                             uint64_t stream_generation) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (closed_ || !authorized_ || type != StreamType::Type111 ||
      parent_generation != generation_ || stream_generation == 0)
    return false;
  Binding& b = binding(type);
  if (!b.id || b.ended || b.generation != stream_generation ||
      !receiver_.admitted_stream(type, b.id, generation_))
    return false;
  b.media_enabled = true;
  return true;
}

AuthorizedMediaProvider::Result AuthorizedMediaProvider::enqueue(Unit unit) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (closed_ || !authorized_) return Result::Unauthorized;
  if (unit.type != StreamType::Type110 && unit.type != StreamType::Type111) return Result::Invalid;
  Binding& b = binding(unit.type);
  if (!b.media_enabled || unit.session_id != session_id_ || unit.session_generation != generation_ ||
      unit.stream_generation != b.generation || unit.connection_id != b.id || !b.id || b.ended)
    return Result::Stale;
  if (!receiver_.admitted_stream(unit.type, b.id, generation_)) return Result::Stale;
  const size_t size = unit.access_unit.size() + unit.codec_configuration.size();
  if (unit.access_unit.empty() || size > kMaxUnit || unit.width == 0 || unit.height == 0 ||
      unit.width > 4096 || unit.height > 4096) return Result::Invalid;
  if (unit.codec_configuration.empty() || unit.codec_configuration.size() > 64U * 1024U)
    return Result::Invalid;
  if (b.width != unit.width || b.height != unit.height)
    return Result::Invalid;
  const bool first_configuration = b.codec_configuration.empty();
  if (!first_configuration && b.codec_configuration != unit.codec_configuration) {
    if (unit.type == StreamType::Type111) {
      // A same-generation parameter-set change has no established decoder
      // reconfiguration contract. Retire only the secondary stream rather
      // than let mismatched bytes reach its existing decoder.
      b.ended = true;
      b.media_enabled = false;
      for (auto it = queue_.begin(); it != queue_.end();) {
        if (it->type == unit.type && it->connection_id == unit.connection_id &&
            it->stream_generation == unit.stream_generation) {
          retained_bytes_ -= it->access_unit.size() + it->codec_configuration.size();
          it = queue_.erase(it);
        } else {
          ++it;
        }
      }
      receiver_.close_stream(unit.type);
    }
    return Result::Invalid;
  }
  if (unit.type == StreamType::Type111 &&
      (queue_.size() >= kMaxQueue - kPrimaryQueueReserve ||
       retained_bytes_ > kMaxRetained - kPrimaryByteReserve ||
       size > kMaxRetained - kPrimaryByteReserve - retained_bytes_))
    return Result::Backpressure;
  if (queue_.size() >= kMaxQueue || size > kMaxRetained - retained_bytes_) return Result::Backpressure;
  if (first_configuration) {
    // Deliver receiver-owned parameter sets to this exact decoder before any
    // access unit is queued. This is the seam the JMCS Type-1 callback must
    // eventually populate; JNI currently supplies lab-only configuration.
    if (!receiver_.configure_stream(unit.type, unit.connection_id,
            unit.session_generation, unit.stream_generation, unit.width,
            unit.height, unit.codec_configuration)) {
      if (unit.type == StreamType::Type111) {
        b.ended = true;
        b.media_enabled = false;
        receiver_.close_stream(unit.type);
      }
      return Result::Failed;
    }
    b.codec_configuration = unit.codec_configuration;
  }
  retained_bytes_ += size;
  queue_.push_back(std::move(unit));
  return Result::Accepted;
}

AuthorizedMediaProvider::Result AuthorizedMediaProvider::drain_one() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (closed_ || !authorized_) return Result::Unauthorized;
  if (queue_.empty()) return Result::Invalid;
  Unit unit = std::move(queue_.front()); queue_.pop_front();
  retained_bytes_ -= unit.access_unit.size() + unit.codec_configuration.size();
  Binding& b = binding(unit.type);
  if (!b.media_enabled || b.ended || b.generation != unit.stream_generation || b.id != unit.connection_id)
    return Result::Stale;
  if (!receiver_.admitted_stream(unit.type, b.id, generation_)) return Result::Stale;
  std::vector<uint8_t> packet;
  const size_t size = unit.access_unit.size();
  packet.reserve(15 + size);
  append_u64(packet, generation_);
  packet.push_back(static_cast<uint8_t>(unit.type));
  packet.push_back(static_cast<uint8_t>(b.id >> 8)); packet.push_back(static_cast<uint8_t>(b.id));
  const uint32_t n = static_cast<uint32_t>(size);
  for (int i = 24; i >= 0; i -= 8) packet.push_back(static_cast<uint8_t>(n >> i));
  packet.insert(packet.end(), unit.access_unit.begin(), unit.access_unit.end());
  if (receiver_.ingest(generation_, b.id, packet, unit.presentation_time)) return Result::Accepted;
  if (unit.type == StreamType::Type111) {
    b.ended = true;
    b.media_enabled = false;
    for (auto it = queue_.begin(); it != queue_.end();) {
      if (it->type == unit.type && it->connection_id == unit.connection_id &&
          it->stream_generation == unit.stream_generation) {
        retained_bytes_ -= it->access_unit.size() + it->codec_configuration.size();
        it = queue_.erase(it);
      } else {
        ++it;
      }
    }
  }
  return Result::Failed;
}

bool AuthorizedMediaProvider::end_stream(StreamType type, uint64_t stream_generation,
                                         uint64_t timestamp) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (closed_ || !authorized_ || (type != StreamType::Type110 && type != StreamType::Type111)) return false;
  Binding& b = binding(type);
  if (!b.id || !b.media_enabled || b.ended || b.generation != stream_generation) return false;
  for (const auto& unit : queue_) if (unit.type == type) return false;
  if (!receiver_.signal_end_of_stream(generation_, type, timestamp)) return false;
  b.ended = true;
  b.media_enabled = false;
  return true;
}

bool AuthorizedMediaProvider::close_stream(StreamType type, uint64_t stream_generation) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (closed_ || !authorized_ ||
      (type != StreamType::Type110 && type != StreamType::Type111)) return false;
  return close_stream_locked(type, stream_generation, false);
}

bool AuthorizedMediaProvider::withdraw_parent_type111(uint64_t parent_generation) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (parent_generation == 0 || parent_generation != generation_) return false;
  if (closed_ || !authorized_) return false;
  parent_ended_ = true;
  return close_stream_locked(StreamType::Type111, secondary_.generation, true);
}

bool AuthorizedMediaProvider::close_stream_locked(StreamType type,
    uint64_t stream_generation, bool idempotent) {
  Binding& b = binding(type);
  if (b.generation != stream_generation) return false;
  if (!b.id) return idempotent && (b.generation == 0 || b.ended);

  // Stop queue ownership before asking ReceiverGeneration to destroy the
  // decoder. This call is synchronous: the caller may release its borrowed
  // Surface only after close_stream returns.
  for (auto it = queue_.begin(); it != queue_.end();) {
    if (it->type == type) {
      retained_bytes_ -= it->access_unit.size() + it->codec_configuration.size();
      it = queue_.erase(it);
    } else {
      ++it;
    }
  }
  receiver_.close_stream(type);
  b.id = 0;
  b.width = 0;
  b.height = 0;
  b.codec_configuration.clear();
  b.ended = true;
  b.media_enabled = false;
  return true;
}

void AuthorizedMediaProvider::close() noexcept {
  std::lock_guard<std::mutex> lock(mutex_);
  closed_ = true; queue_.clear(); retained_bytes_ = 0;
  primary_ = {}; secondary_ = {};
}
size_t AuthorizedMediaProvider::pending() const noexcept {
  std::lock_guard<std::mutex> lock(mutex_);
  return queue_.size();
}
size_t AuthorizedMediaProvider::retained_bytes() const noexcept {
  std::lock_guard<std::mutex> lock(mutex_);
  return retained_bytes_;
}
bool AuthorizedMediaProvider::active() const noexcept {
  std::lock_guard<std::mutex> lock(mutex_);
  return authorized_ && !closed_;
}
}  // namespace claritylink
