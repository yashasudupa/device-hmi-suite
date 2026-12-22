#pragma once

#include <array>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <chrono>
#include <thread>
#include <vector>

namespace fia_core {

struct TelemetryFrame {
    static constexpr std::size_t packed_size = 10;

    std::uint16_t seq_id;
    std::uint32_t timestamp_us;
    std::int16_t value;
    std::uint16_t crc16;

    explicit TelemetryFrame(std::uint16_t seq_id,
                            std::uint32_t timestamp_us,
                            std::int16_t value,
                            std::uint16_t crc16) noexcept;

    std::array<std::uint8_t, packed_size> pack() const noexcept;
    static std::optional<TelemetryFrame> unpack(const std::uint8_t* data,
                                                std::size_t len) noexcept;
};

class FrameQueue {
public:
    FrameQueue() = default;
    FrameQueue(const FrameQueue&) = delete;
    FrameQueue& operator=(const FrameQueue&) = delete;
    FrameQueue(FrameQueue&& other) noexcept;
    FrameQueue& operator=(FrameQueue&&) = delete;
    void shutdown();
    bool is_shutdown() const;

    void push(TelemetryFrame frame);
    std::optional<TelemetryFrame> wait_pop();
    std::optional<TelemetryFrame> try_pop();
    std::size_t size() const;

private:
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    std::deque<TelemetryFrame> frames_;
    bool shutdown_{false};
};

class FrameFilter {
public:
    explicit FrameFilter(std::int16_t minimum_value) noexcept;

    bool operator()(const TelemetryFrame& frame) noexcept;
    std::size_t accepted_count() const noexcept;
    static bool callback(const TelemetryFrame& frame, void* context) noexcept;

private:
    std::int16_t minimum_value_;
    std::size_t accepted_count_ = 0;
};

}  // namespace fia_core

// The caller must ensure DMA data is cache-coherent before this function reads it.
extern "C" bool mcu_rx_callback(const std::uint8_t* data, std::size_t len);

// Task-context only: queue synchronization and storage are not ISR-safe.
bool mcu_rx_callback(const std::uint8_t* data,
                     std::size_t len,
                     fia_core::FrameQueue& queue);
