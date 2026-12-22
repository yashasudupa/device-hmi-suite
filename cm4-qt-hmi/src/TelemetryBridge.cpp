#include "TelemetryBridge.hpp"

namespace fia_hmi {

TelemetryBridge::TelemetryBridge(QObject* parent) : QObject(parent) {}

void TelemetryBridge::onFrameReceived(quint16 seq_id, quint64 timestamp_us,
                                     qint16 value, quint64 accepted_count,
                                     quint64 dropped_count,
                                     quint64 crc_rejects) {
    seq_id_ = seq_id;
    timestamp_us_ = timestamp_us;
    value_ = value;
    accepted_count_ = accepted_count;
    dropped_count_ = dropped_count;
    if (crc_rejects > crc_rejects_) {
        crc_rejects_ = crc_rejects;
    }
    crc_valid_ = true;
    emit telemetryChanged();
}

void TelemetryBridge::onCrcRejectsUpdated(quint64 crc_rejects) {
    if (crc_rejects <= crc_rejects_) {
        return;
    }
    crc_rejects_ = crc_rejects;
    emit telemetryChanged();
}

} // namespace fia_hmi  