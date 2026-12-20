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
#include "fia_core.hpp"

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);

    fia_hmi::TelemetryBridge bridge;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("telemetryBridge"), &bridge);

    const QUrl url(QStringLiteral("qrc:/FiaHmi/qml/Main.qml"));
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    engine.load(url);

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    fia_core::FrameQueue queue;
    std::atomic<bool> running{true};

    // Producer: constructs 4-arg TelemetryFrame values and pushes to FrameQueue
    std::thread producer([&queue, &running]() {
        uint16_t seq = 1;
        while (running.load(std::memory_order_acquire)) {
            const auto ts_ms = static_cast<uint32_t>(
                std::chrono::steady_clock::now().time_since_epoch().count() / 1000000);
            const auto val = static_cast<int16_t>(100 + (seq % 50));
            const uint16_t crc = static_cast<uint16_t>(seq ^ val);

            fia_core::TelemetryFrame frame{seq, ts_ms, val, crc};
            ++seq;

            queue.push(frame);
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    });

    // Consumer: drains optional frames from FrameQueue, filters, marshals to UI thread
    std::thread consumer([&queue, &bridge, &running]() {
        fia_core::FrameFilter filter(0);
        uint64_t accepted = 0;
        uint64_t dropped = 0;

        while (running.load(std::memory_order_acquire)) {
            std::optional<fia_core::TelemetryFrame> frame = queue.try_pop();
            if (!frame.has_value()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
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
            const auto val = static_cast<qint16>(frame->value);
            const auto acc = static_cast<quint64>(accepted);
            const auto drp = static_cast<quint64>(dropped);

            QMetaObject::invokeMethod(
                &bridge,
                [&bridge, seq, ts_us, val, acc, drp, keep]() {
                    bridge.onFrameReceived(seq, ts_us, val, acc, drp, keep);
                },
                Qt::QueuedConnection);
        }
    });

    const int rc = app.exec();

    running.store(false, std::memory_order_release);
    if (producer.joinable()) {
        producer.join();
    }
    if (consumer.joinable()) {
        consumer.join();
    }
    return rc;
}