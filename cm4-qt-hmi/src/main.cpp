#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QMetaObject>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <thread>

#include "TelemetryBridge.hpp"
#include "WireFrame.hpp"
#include "fia_core.hpp"

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    int rc = -1;
    {
        fia_core::FrameQueue queue;
        std::atomic<bool> running{true};
        std::atomic<bool> producer_done{false};
        std::atomic<std::uint64_t> crc_rejects{0U};
        fia_hmi::TelemetryBridge bridge;

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("telemetryBridge"), &bridge);

        const QUrl url(QStringLiteral("qrc:/FiaHmi/qml/Main.qml"));
        QObject::connect(
            &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
            []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
        engine.load(url);

        if (engine.rootObjects().isEmpty()) {
            running.store(false, std::memory_order_release);
            queue.shutdown();
            return -1;
        }

        std::thread producer([&queue, &running, &producer_done, &crc_rejects,
                              &bridge]() {
            std::uint16_t seq = 1U;
            while (running.load(std::memory_order_acquire)) {
                const auto timestamp_us = static_cast<std::uint32_t>(
                    std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now().time_since_epoch())
                        .count());
                const auto value = static_cast<std::int16_t>(100 + (seq % 50U));
                const auto wire_frame =
                    fia_hmi::pack_wire_frame(seq, timestamp_us, value);
                if (!fia_hmi::ingest_wire_frame(wire_frame.data(), wire_frame.size(),
                                                queue, crc_rejects)) {
                    const auto rejects = static_cast<quint64>(
                        crc_rejects.load(std::memory_order_relaxed));
                    QMetaObject::invokeMethod(
                        &bridge,
                        [&bridge, rejects]() { bridge.onCrcRejectsUpdated(rejects); },
                        Qt::QueuedConnection);
                }
                ++seq;
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            producer_done.store(true, std::memory_order_release);
        });

        std::thread consumer([&queue, &bridge, &producer_done, &crc_rejects]() {
            fia_core::FrameFilter filter(0);
            std::uint64_t accepted = 0U;
            std::uint64_t dropped = 0U;

            while (true) {
                const std::optional<fia_core::TelemetryFrame> frame = queue.wait_pop();
                if (!frame.has_value()) {
                    if (producer_done.load(std::memory_order_acquire)) {
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    continue;
                }

                const bool keep = filter(*frame);
                if (keep) {
                    ++accepted;
                } else {
                    ++dropped;
                }

                const auto seq = static_cast<quint16>(frame->seq_id);
                const auto ts_us = static_cast<quint64>(frame->timestamp_us);
                const auto value = static_cast<qint16>(frame->value);
                const auto acc = static_cast<quint64>(accepted);
                const auto drp = static_cast<quint64>(dropped);
                const auto rejects = static_cast<quint64>(
                    crc_rejects.load(std::memory_order_relaxed));

                QMetaObject::invokeMethod(
                    &bridge,
                    [&bridge, seq, ts_us, value, acc, drp, rejects]() {
                        bridge.onFrameReceived(seq, ts_us, value, acc, drp, rejects);
                    },
                    Qt::QueuedConnection);
            }
        });

        rc = app.exec();

        running.store(false, std::memory_order_release);
        queue.shutdown();
        if (producer.joinable()) {
            producer.join();
        }
        if (consumer.joinable()) {
            consumer.join();
        }
    }
    return rc;
}