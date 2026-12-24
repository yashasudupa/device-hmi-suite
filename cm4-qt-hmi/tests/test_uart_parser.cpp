#include "UartFrameParser.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <vector>

namespace {

std::uint16_t crc16_ccitt(const std::uint8_t* data, std::size_t len) {
    std::uint16_t crc = 0xFFFF;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= static_cast<std::uint16_t>(data[i]) << 8;
        for (int b = 0; b < 8; ++b) {
            if ((crc & 0x8000U) != 0) {
                crc = static_cast<std::uint16_t>((crc << 1) ^ 0x1021U);
            } else {
                crc = static_cast<std::uint16_t>(crc << 1);
            }
        }
    }
    return crc;
}

std::array<std::uint8_t, fia_core::TelemetryFrame::packed_size>
make_wire_frame(std::uint16_t seq, std::uint32_t ts_us, std::int16_t value) {
    const fia_core::TelemetryFrame frame{seq, ts_us, value, 0};
    auto wire = frame.pack();

    const std::uint16_t crc = crc16_ccitt(wire.data(), wire.size() - 2);
    wire[wire.size() - 2] = static_cast<std::uint8_t>((crc >> 8) & 0xFFU);
    wire[wire.size() - 1] = static_cast<std::uint8_t>(crc & 0xFFU);
    return wire;
}
}  // namespace

TEST(UartFrameParserTest, ReassemblesFragmentedFrame) {
    fia_hmi::UartFrameParser parser(256);
    fia_hmi::UartRxStats stats;
    fia_core::FrameQueue queue;

    const auto wire = make_wire_frame(1, 1000, 42);
    parser.push_bytes(wire.data(), 1, queue, stats);
    parser.push_bytes(wire.data() + 1, 3, queue, stats);
    parser.push_bytes(wire.data() + 4, wire.size() - 4, queue, stats);

    EXPECT_EQ(stats.crc_rejects.load(), 0U);
    EXPECT_EQ(stats.resync_shifts.load(), 0U);
    EXPECT_EQ(stats.ring_overflows.load(), 0U);

    const auto popped = queue.try_pop();
    ASSERT_TRUE(popped.has_value());
    EXPECT_EQ(popped->seq_id, 1U);
    EXPECT_EQ(popped->value, 42);
}

TEST(UartFrameParserTest, ResyncsAfterLeadingNoise) {
    fia_hmi::UartFrameParser parser(256);
    fia_hmi::UartRxStats stats;
    fia_core::FrameQueue queue;

    const auto wire = make_wire_frame(7, 2500, -15);
    std::vector<std::uint8_t> stream = {0xDE, 0xAD, 0xBE};
    stream.insert(stream.end(), wire.begin(), wire.end());

    parser.push_bytes(stream.data(), stream.size(), queue, stats);

    EXPECT_GE(stats.resync_shifts.load(), 3U);
    EXPECT_EQ(stats.ring_overflows.load(), 0U);

    const auto popped = queue.try_pop();
    ASSERT_TRUE(popped.has_value());
    EXPECT_EQ(popped->seq_id, 7U);
    EXPECT_EQ(popped->value, -15);
}

TEST(UartFrameParserTest, TracksRingOverflowsOnSmallBuffer) {
    fia_hmi::UartFrameParser parser(12);
    fia_hmi::UartRxStats stats;
    fia_core::FrameQueue queue;

    const auto wire = make_wire_frame(9, 5000, 123);
    std::vector<std::uint8_t> burst;
    for (int i = 0; i < 4; ++i) {
        burst.insert(burst.end(), wire.begin(), wire.end());
    }

    parser.push_bytes(burst.data(), burst.size(), queue, stats);

    EXPECT_GT(stats.ring_overflows.load(), 0U);
    EXPECT_EQ(stats.bytes_read.load(), burst.size());
}

TEST(UartFrameParserTest, EntersOverflowRecoveryOnSustainedGarbage) {
    fia_hmi::UartFrameParser parser(256);
    fia_hmi::UartRxStats stats;
    fia_core::FrameQueue queue;

    const std::vector<std::uint8_t> garbage(128, 0x5A);
    parser.push_bytes(garbage.data(), garbage.size(), queue, stats);

    EXPECT_EQ(parser.state(), fia_hmi::FramingState::OverflowRecovery);
    EXPECT_GT(stats.resync_drops.load(), 0U);
    EXPECT_EQ(stats.ring_overflows.load(), 0U);
}