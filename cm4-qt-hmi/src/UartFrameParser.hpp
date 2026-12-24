#pragma once

#include "WireFrame.hpp"
#include "fia_core.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace fia_hmi {

enum class FramingState : std::uint8_t {
    Resyncing,        // Sliding past invalid/misaligned bytes
    Collecting,       // Enough bytes buffered to validate 10-byte window
    OverflowRecovery  // Dropped backlog after sustained CRC mismatches
};

struct UartRxStats {
    std::atomic<std::uint64_t> crc_rejects{0};
    std::atomic<std::uint64_t> resync_shifts{0};
    std::atomic<std::uint64_t> resync_drops{0};
    std::atomic<std::uint64_t> ring_overflows{0};
    std::atomic<std::uint64_t> bytes_read{0};
};

class UartFrameParser {
public:
    static constexpr std::size_t kFrameLen = fia_core::TelemetryFrame::packed_size;

    explicit UartFrameParser(std::size_t capacity = 2048)
        : buf_(capacity < kFrameLen ? kFrameLen : capacity) {}

    void push_bytes(const std::uint8_t* data,
                    std::size_t len,
                    fia_core::FrameQueue& queue,
                    UartRxStats& stats) {
        if (data == nullptr || len == 0) {
            return;
        }

        stats.bytes_read.fetch_add(len, std::memory_order_relaxed);

        for (std::size_t i = 0; i < len; ++i) {
            if (size_ == buf_.size()) {
                tail_ = (tail_ + 1) % buf_.size();
                --size_;
                stats.ring_overflows.fetch_add(1, std::memory_order_relaxed);
            }
            buf_[head_] = data[i];
            head_ = (head_ + 1) % buf_.size();
            ++size_;
        }

        drain_frames(queue, stats);
    }

    FramingState state() const noexcept { return state_; }
    std::size_t buffered_bytes() const noexcept { return size_; }

private:
    std::vector<std::uint8_t> buf_;
    std::size_t head_{0};
    std::size_t tail_{0};
    std::size_t size_{0};
    std::size_t consecutive_rejects{0};
    FramingState state_{FramingState::Resyncing};

    void drain_frames(fia_core::FrameQueue& queue, UartRxStats& stats) {
        std::array<std::uint8_t, kFrameLen> window{};

        while (size_ >= kFrameLen) {
            if (state_ == FramingState::Resyncing) {
                state_ = FramingState::Collecting;
            }

            for (std::size_t i = 0; i < kFrameLen; ++i) {
                window[i] = buf_[(tail_ + i) % buf_.size()];
            }

            if (has_valid_wire_crc(window.data(), window.size())) {
                ingest_wire_frame(window.data(), window.size(), queue, stats.crc_rejects);
                tail_ = (tail_ + kFrameLen) % buf_.size();
                size_ -= kFrameLen;
                consecutive_rejects = 0;
                state_ = FramingState::Collecting;
            } else {
                stats.crc_rejects.fetch_add(1, std::memory_order_relaxed);
                stats.resync_shifts.fetch_add(1, std::memory_order_relaxed);
                tail_ = (tail_ + 1) % buf_.size();
                --size_;
                ++consecutive_rejects;

                if (consecutive_rejects >= (kFrameLen * 4) && size_ > kFrameLen) {
                    const std::size_t drop = size_ / 2;
                    tail_ = (tail_ + drop) % buf_.size();
                    size_ -= drop;
                    stats.resync_drops.fetch_add(drop, std::memory_order_relaxed);
                    consecutive_rejects = 0;
                    state_ = FramingState::OverflowRecovery;
                }
                else if (state_ != FramingState::OverflowRecovery) {
                    state_ = FramingState::Resyncing;
                }
            }
        }
    }
};

}  // namespace fia_hmi