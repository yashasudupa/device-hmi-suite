#include "WireFrame.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>

namespace {

TEST(WireFrameTest, Crc16CcittMatchesStandardCheckValue) {
    constexpr std::uint8_t kCheckBytes[] = {'1', '2', '3', '4', '5',
                                            '6', '7', '8', '9'};
    EXPECT_EQ(fia_hmi::crc16_ccitt(kCheckBytes, sizeof(kCheckBytes)), 0x29B1U);
}

TEST(WireFrameTest, RejectsCorruptBytesBeforeQueueAndFilter) {
    fia_core::FrameQueue queue;
    std::atomic<std::uint64_t> crc_rejects{0U};
    const auto frame = fia_hmi::pack_wire_frame(7U, 1234U, 42);
    auto corrupted = frame;
    corrupted[4] ^= 0x01U;

    EXPECT_FALSE(fia_hmi::ingest_wire_frame(corrupted.data(), corrupted.size(),
                                            queue, crc_rejects));
    EXPECT_EQ(queue.size(), 0U);
    EXPECT_EQ(crc_rejects.load(), 1U);
}

TEST(WireFrameTest, BurstAboveSixtyFramesPerSecondTracksQueueAndCrcRejects) {
    constexpr std::uint16_t kBurstFrames = 240U;
    fia_core::FrameQueue queue;
    std::atomic<std::uint64_t> crc_rejects{0U};
    std::size_t queue_high_water = 0U;
    const auto start = std::chrono::steady_clock::now();

    for (std::uint16_t seq = 0U; seq < kBurstFrames; ++seq) {
        auto bytes = fia_hmi::pack_wire_frame(seq, 100000U + seq, 10);
        if (seq % 20U == 0U) {
            bytes[0] ^= 0x80U;
        }
        if (fia_hmi::ingest_wire_frame(bytes.data(), bytes.size(), queue,
                                       crc_rejects)) {
            queue_high_water = std::max(queue_high_water, queue.size());
        }
    }

    const auto elapsed = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - start);
    const auto received = kBurstFrames - crc_rejects.load();
    const auto frames_per_second = static_cast<double>(received) / elapsed.count();

    std::clog << "wire burst: " << frames_per_second
              << " frames/s, queue high-water=" << queue_high_water
              << ", crc_rejects=" << crc_rejects.load() << '\n';

    EXPECT_GT(frames_per_second, 60.0);
    EXPECT_EQ(queue_high_water, received);
    EXPECT_EQ(queue.size(), received);
    EXPECT_EQ(crc_rejects.load(), kBurstFrames / 20U);

    fia_core::FrameFilter filter{0};
    while (const auto frame = queue.try_pop()) {
        EXPECT_TRUE(filter(*frame));
    }
    EXPECT_EQ(filter.accepted_count(), received);
}

}  // namespace
