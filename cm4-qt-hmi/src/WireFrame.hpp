#pragma once

#include "fia_core.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace fia_hmi {

constexpr std::uint16_t crc16_ccitt(const std::uint8_t* data,
                                    std::size_t length) noexcept {
    std::uint16_t crc = 0xFFFFU;
    for (std::size_t index = 0; index < length; ++index) {
        crc ^= static_cast<std::uint16_t>(data[index]) << 8U;
        for (unsigned bit = 0; bit < 8U; ++bit) {
            crc = (crc & 0x8000U) != 0U
                      ? static_cast<std::uint16_t>((crc << 1U) ^ 0x1021U)
                      : static_cast<std::uint16_t>(crc << 1U);
        }
    }
    return crc;
}

inline bool has_valid_wire_crc(const std::uint8_t* data,
                               std::size_t length) noexcept {
    if (data == nullptr || length != fia_core::TelemetryFrame::packed_size) {
        return false;
    }

    const auto expected = static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(data[length - 2U]) << 8U) |
        static_cast<std::uint16_t>(data[length - 1U]));
    return crc16_ccitt(data, length - 2U) == expected;
}

inline std::array<std::uint8_t, fia_core::TelemetryFrame::packed_size>
pack_wire_frame(std::uint16_t seq_id, std::uint32_t timestamp_us,
                std::int16_t value) noexcept {
    auto bytes = fia_core::TelemetryFrame{seq_id, timestamp_us, value, 0U}.pack();
    const auto crc = crc16_ccitt(bytes.data(), bytes.size() - 2U);
    bytes[bytes.size() - 2U] = static_cast<std::uint8_t>(crc >> 8U);
    bytes[bytes.size() - 1U] = static_cast<std::uint8_t>(crc & 0xFFU);
    return bytes;
}

inline bool ingest_wire_frame(const std::uint8_t* data, std::size_t length,
                              fia_core::FrameQueue& queue,
                              std::atomic<std::uint64_t>& crc_rejects) {
    if (!has_valid_wire_crc(data, length)) {
        crc_rejects.fetch_add(1U, std::memory_order_relaxed);
        return false;
    }
    return mcu_rx_callback(data, length, queue);
}

}  // namespace fia_hmi
