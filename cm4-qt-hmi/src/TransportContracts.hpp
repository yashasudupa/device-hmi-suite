//Adapter Seam + Startup Factory + Events
#pragma once

#include "fia_core.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <variant>

namespace fia_hmi {

enum class TransportMode {
    Synthetic,
    Uart
};

struct TransportConfig {
    TransportMode mode{TransportMode::Synthetic};
    std::string device{"/dev/ttyAMA1"};
    int baud_rate{921600};
    int poll_timeout_ms{50};
};

class IByteSource {
public:
    virtual ~IByteSource() = default;

    // > 0: bytes read, 0: timeout/no data, -1: fatal error (sets err)
    virtual int read_poll(std::uint8_t* dst,
                          std::size_t max_len,
                          int timeout_ms,
                          std::string& err) = 0;
    virtual void close() noexcept = 0;
};

struct FrameAcceptedEvent {
    fia_core::TelemetryFrame frame;
};

struct CrcRejectedEvent {
    std::uint64_t total_rejects{0};
};

struct FramingResyncEvent {
    std::uint64_t shifts{0};
};

struct RingOverflowEvent {
    std::uint64_t drops{0};
};

using TelemetryEvent = std::variant<
    FrameAcceptedEvent,
    CrcRejectedEvent,
    FramingResyncEvent,
    RingOverflowEvent>;

// Factory called once at startup—never on the producer/ISR hot path.
std::unique_ptr<IByteSource> make_byte_source(const TransportConfig& cfg, std::string& err);

}  // namespace fia_hmi
