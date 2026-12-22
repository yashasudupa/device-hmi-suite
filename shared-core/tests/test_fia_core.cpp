#include "fia_core.hpp"

#include <gtest/gtest.h>

#include <type_traits>
#include <utility>

namespace {

static_assert(std::is_nothrow_move_constructible<fia_core::FrameQueue>::value,
              "FrameQueue move construction must be noexcept");

fia_core::TelemetryFrame sample_frame() {
    return fia_core::TelemetryFrame{0x1234U, 0x01020304U, -123, 0xABCDU};
}

TEST(TelemetryFrameTest, PackAndUnpackPreserveFields) {
    const auto frame = sample_frame();
    const auto bytes = frame.pack();

    EXPECT_EQ(bytes[0], 0x12U);
    EXPECT_EQ(bytes[1], 0x34U);
    EXPECT_EQ(bytes[2], 0x01U);
    EXPECT_EQ(bytes[5], 0x04U);

    const auto decoded = fia_core::TelemetryFrame::unpack(bytes.data(), bytes.size());
    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->seq_id, frame.seq_id);
    EXPECT_EQ(decoded->timestamp_us, frame.timestamp_us);
    EXPECT_EQ(decoded->value, frame.value);
    EXPECT_EQ(decoded->crc16, frame.crc16);
}

TEST(TelemetryFrameTest, RejectsNullOrIncorrectLength) {
    const auto frame = sample_frame();
    const auto bytes = frame.pack();

    EXPECT_FALSE(fia_core::TelemetryFrame::unpack(nullptr, bytes.size()).has_value());
    EXPECT_FALSE(fia_core::TelemetryFrame::unpack(bytes.data(), bytes.size() - 1U)
                     .has_value());
}

TEST(FrameQueueTest, PushPopAndMove) {
    fia_core::FrameQueue queue;
    const auto frame = sample_frame();
    queue.push(frame);

    fia_core::FrameQueue moved_queue{std::move(queue)};
    EXPECT_EQ(moved_queue.size(), 1U);

    const auto popped = moved_queue.try_pop();
    ASSERT_TRUE(popped.has_value());
    EXPECT_EQ(popped->seq_id, frame.seq_id);
    EXPECT_FALSE(moved_queue.try_pop().has_value());
}

TEST(FrameQueueTest, WaitPopReturnsPushedFrame) {
    fia_core::FrameQueue queue;
    const auto frame = sample_frame();
    queue.push(frame);

    const auto popped = queue.wait_pop();
    ASSERT_TRUE(popped.has_value());
    EXPECT_EQ(popped->timestamp_us, frame.timestamp_us);
}

TEST(FrameFilterTest, AppliesThresholdAndTracksAcceptedFrames) {
    fia_core::FrameFilter filter{0};
    const auto rejected = fia_core::TelemetryFrame{1U, 2U, -1, 0U};
    const auto accepted = fia_core::TelemetryFrame{2U, 3U, 0, 0U};

    EXPECT_FALSE(filter(rejected));
    EXPECT_TRUE(fia_core::FrameFilter::callback(accepted, &filter));
    EXPECT_EQ(filter.accepted_count(), 1U);
    EXPECT_FALSE(fia_core::FrameFilter::callback(accepted, nullptr));
}

TEST(McuRxCallbackTest, ValidatesAndQueuesFrames) {
    const auto frame = sample_frame();
    const auto bytes = frame.pack();
    fia_core::FrameQueue queue;

    EXPECT_TRUE(mcu_rx_callback(bytes.data(), bytes.size()));
    EXPECT_TRUE(mcu_rx_callback(bytes.data(), bytes.size(), queue));
    EXPECT_FALSE(mcu_rx_callback(bytes.data(), bytes.size() - 1U));

    const auto received = queue.try_pop();
    ASSERT_TRUE(received.has_value());
    EXPECT_EQ(received->seq_id, frame.seq_id);
    EXPECT_EQ(received->value, frame.value);
}

TEST(FrameQueueTest, ShutdownWakesEmptyWaitPop) {
    fia_core::FrameQueue queue;
    std::atomic<bool> returned_nullopt{false};

    std::thread consumer([&]() {
        auto frame = queue.wait_pop();
        returned_nullopt.store(!frame.has_value(), std::memory_order_release);
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    queue.shutdown();
    consumer.join();

    EXPECT_TRUE(returned_nullopt.load(std::memory_order_acquire));
}

TEST(FrameQueueTest, ShutdownDrainsQueuedFramesBeforeNullopt) {
    fia_core::FrameQueue queue;
    constexpr int kCount = 5;

    for (int i = 0; i < kCount; ++i) {
        queue.push(fia_core::TelemetryFrame(
            static_cast<uint16_t>(i),
            static_cast<uint32_t>(1000 + i),
            static_cast<int16_t>(i * 10),
            0xABCD));
    }
    queue.shutdown();

    std::vector<uint16_t> seqs;
    while (auto frame = queue.wait_pop()) {
        seqs.push_back(frame->seq_id);
    }

    ASSERT_EQ(seqs.size(), static_cast<size_t>(kCount));
    for (int i = 0; i < kCount; ++i) {
        EXPECT_EQ(seqs[i], static_cast<uint16_t>(i));
    }
}

}  // namespace
