#include "fia_core.hpp"

#include <utility>

namespace fia_core {
namespace {

std::uint16_t read_u16(const std::uint8_t* data) noexcept {
    return static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(data[0]) << 8U) |
        static_cast<std::uint16_t>(data[1]));
}

std::uint32_t read_u32(const std::uint8_t* data) noexcept {
    return (static_cast<std::uint32_t>(data[0]) << 24U) |
           (static_cast<std::uint32_t>(data[1]) << 16U) |
           (static_cast<std::uint32_t>(data[2]) << 8U) |
           static_cast<std::uint32_t>(data[3]);
}

void write_u16(std::uint8_t* data, std::uint16_t value) noexcept {
    data[0] = static_cast<std::uint8_t>(value >> 8U);
    data[1] = static_cast<std::uint8_t>(value & 0xFFU);
}

void write_u32(std::uint8_t* data, std::uint32_t value) noexcept {
    data[0] = static_cast<std::uint8_t>(value >> 24U);
    data[1] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
    data[2] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    data[3] = static_cast<std::uint8_t>(value & 0xFFU);
}

std::int16_t read_i16(const std::uint8_t* data) noexcept {
    const auto raw = read_u16(data);
    const auto signed_value = raw <= 0x7FFFU
                                 ? static_cast<std::int32_t>(raw)
                                 : static_cast<std::int32_t>(raw) - 0x10000;
    return static_cast<std::int16_t>(signed_value);
}

}  // namespace

TelemetryFrame::TelemetryFrame(std::uint16_t seq_id_value,
                               std::uint32_t timestamp_us_value,
                               std::int16_t value_value,
                               std::uint16_t crc16_value) noexcept
    : seq_id(seq_id_value),
      timestamp_us(timestamp_us_value),
      value(value_value),
      crc16(crc16_value) {}

std::array<std::uint8_t, TelemetryFrame::packed_size>
TelemetryFrame::pack() const noexcept {
    std::array<std::uint8_t, packed_size> bytes{};
    write_u16(bytes.data(), seq_id);
    write_u32(bytes.data() + 2, timestamp_us);
    write_u16(bytes.data() + 6, static_cast<std::uint16_t>(value));
    write_u16(bytes.data() + 8, crc16);
    return bytes;
}

std::optional<TelemetryFrame> TelemetryFrame::unpack(const std::uint8_t* data,
                                                     std::size_t len) noexcept {
    if (data == nullptr || len != packed_size) {
        return std::nullopt;
    }

    return TelemetryFrame{read_u16(data),
                          read_u32(data + 2),
                          read_i16(data + 6),
                          read_u16(data + 8)};
}

FrameQueue::FrameQueue(FrameQueue&& other) noexcept {
    std::unique_lock<std::mutex> lock(other.mutex_);
    frames_ = std::move(other.frames_);
}

void FrameQueue::push(TelemetryFrame frame) {
    {
        std::unique_lock<std::mutex> lock(mutex_);
        frames_.push_back(std::move(frame));
    }
    condition_.notify_one();
}

std::optional<TelemetryFrame> FrameQueue::try_pop() {
    std::unique_lock<std::mutex> lock(mutex_);
    if (frames_.empty()) {
        return std::nullopt;
    }
    auto frame = frames_.front();
    frames_.pop_front();
    return frame;
}

std::size_t FrameQueue::size() const {
    std::unique_lock<std::mutex> lock(mutex_);
    return frames_.size();
}

FrameFilter::FrameFilter(std::int16_t minimum_value) noexcept
    : minimum_value_(minimum_value) {}

bool FrameFilter::operator()(const TelemetryFrame& frame) noexcept {
    if (frame.value < minimum_value_) {
        return false;
    }
    ++accepted_count_;
    return true;
}

std::size_t FrameFilter::accepted_count() const noexcept {
    return accepted_count_;
}

bool FrameFilter::callback(const TelemetryFrame& frame, void* context) noexcept {
    if (context == nullptr) {
        return false;
    }
    return (*static_cast<FrameFilter*>(context))(frame);
}

// In FrameQueue implementation (fia_core.cpp)
void FrameQueue::shutdown() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        shutdown_ = true;
    }
    condition_.notify_all();
}

bool FrameQueue::is_shutdown() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return shutdown_;
}

std::optional<TelemetryFrame> FrameQueue::wait_pop() {
    std::unique_lock<std::mutex> lock(mutex_);
    condition_.wait(lock, [this]() { return shutdown_ || !frames_.empty(); });

    if (frames_.empty()) {
        return std::nullopt; // Only reachable when shutdown_ is true and drained
    }

    TelemetryFrame frame = std::move(frames_.front());
    frames_.pop_front(); // or queue_.pop()
    return frame;
}

}  // namespace fia_core

extern "C" bool mcu_rx_callback(const std::uint8_t* data, std::size_t len) {
    return fia_core::TelemetryFrame::unpack(data, len).has_value();
}

bool mcu_rx_callback(const std::uint8_t* data,
                     std::size_t len,
                     fia_core::FrameQueue& queue) {
    auto frame = fia_core::TelemetryFrame::unpack(data, len);
    if (!frame.has_value()) {
        return false;
    }
    queue.push(*frame);
    return true;
}