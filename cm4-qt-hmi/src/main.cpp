#include "TelemetryBridge.hpp"
#include "TransportContracts.hpp"
#include "UartFrameParser.hpp"
#include "WireFrame.hpp"
#include "fia_core.hpp"

#include <QGuiApplication>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>

#include <array>
#include <atomic>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <QUrl>

namespace {

fia_hmi::TransportConfig parse_transport_args(int argc, char* argv[]) {
    fia_hmi::TransportConfig cfg{};
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg{argv[i]};
        if (arg == "--uart" && i + 1 < argc) {
            cfg.mode = fia_hmi::TransportMode::Uart;
            cfg.device = argv[++i];
        } else if (arg == "--baud" && i + 1 < argc) {
            cfg.baud_rate = std::stoi(argv[++i]);
        } else if (arg == "--poll-ms" && i + 1 < argc) {
            cfg.poll_timeout_ms = std::stoi(argv[++i]);
        }
    }
    return cfg;
}

void run_uart_producer(fia_hmi::IByteSource& source,
                       const fia_hmi::TransportConfig& cfg,
                       fia_core::FrameQueue& queue,
                       fia_hmi::UartRxStats& rx_stats,
                       std::atomic<bool>& running) {
    fia_hmi::UartFrameParser parser{2048};
    std::array<std::uint8_t, 256> read_buf{};

    while (running.load(std::memory_order_acquire)) {
        std::string io_err;
        const int n = source.read_poll(
            read_buf.data(), read_buf.size(), cfg.poll_timeout_ms, io_err);
        if (n > 0) {
            parser.push_bytes(
                read_buf.data(), static_cast<std::size_t>(n), queue, rx_stats);
        } else if (n < 0) {
            std::cerr << "[uart] read_poll error: " << io_err << "\n";
            running.store(false, std::memory_order_release);
            break;
        }
    }
}

void run_synthetic_producer(fia_core::FrameQueue& queue,
                            fia_hmi::UartRxStats& rx_stats,
                            std::atomic<bool>& running) {
    // Keep your existing 10-byte big-endian + CRC16-CCITT generator here,
    // feeding ingest_wire_frame(..., queue, rx_stats.crc_rejects).
    (void)queue;
    (void)rx_stats;
    while (running.load(std::memory_order_acquire)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    const auto transport_cfg = parse_transport_args(argc, argv);

    std::string transport_err;
    std::unique_ptr<fia_hmi::IByteSource> byte_source =
        fia_hmi::make_byte_source(transport_cfg, transport_err);

    if (transport_cfg.mode == fia_hmi::TransportMode::Uart && !byte_source) {
        std::cerr << "[uart] failed to open " << transport_cfg.device
                  << " @ " << transport_cfg.baud_rate << ": " << transport_err << "\n";
        return 1;
    }

    QGuiApplication app(argc, argv);
    fia_hmi::TelemetryBridge bridge;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("telemetryBridge", &bridge);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.load(QUrl(QStringLiteral("qrc:/FiaHmi/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    fia_core::FrameQueue queue;
    fia_core::FrameFilter filter{/* threshold */ 0};
    fia_hmi::UartRxStats rx_stats{};
    std::atomic<bool> running{true};

    std::thread producer([&]() {
        if (byte_source) {
            run_uart_producer(*byte_source, transport_cfg, queue, rx_stats, running);
        } else {
            run_synthetic_producer(queue, rx_stats, running);
        }
    });

    std::uint64_t received_count = 0;

    std::thread consumer([&]() {
        while (auto frame = queue.wait_pop()) {
            ++received_count;
            if (!filter(*frame)) {
                continue;
            }
            const auto seq = static_cast<quint16>(frame->seq_id);
            const auto ts_us = static_cast<quint64>(frame->timestamp_us);
            const auto val = static_cast<qint16>(frame->value);
            const auto received = static_cast<quint64>(received_count);   // or your counter
            const auto accepted = static_cast<quint64>(filter.accepted_count());
            const auto rejects = static_cast<quint64>(rx_stats.crc_rejects.load(std::memory_order_relaxed));

            QMetaObject::invokeMethod(
                &bridge,
                [&bridge, seq, ts_us, val, received, accepted, rejects]() {
                bridge.onFrameReceived(seq, ts_us, val, received, accepted, rejects);
                },
                Qt::QueuedConnection);
        }
    });

    const int rc = app.exec();

    // 1. Stop producer
    running.store(false, std::memory_order_release);
    // 2. Wake/close UART fd if active so poll() exits immediately
    if (byte_source) {
        byte_source->close();
    }
    // 3. Shut down queue so consumer drains and exits
    queue.shutdown();
    // 4. Join both threads before any bridge/app teardown
    if (producer.joinable()) {
        producer.join();
    }
    if (consumer.joinable()) {
        consumer.join();
    }
    // 5. Reset transport handle, then stack locals unwind: bridge -> app
    byte_source.reset();
    return rc;
}