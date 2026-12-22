#include <QObject>
#include <cstdint>

namespace fia_hmi {

class TelemetryBridge : public QObject {
    Q_OBJECT
    Q_PROPERTY(quint16 seqId READ seqId NOTIFY telemetryChanged)
    Q_PROPERTY(quint64 timestampUs READ timestampUs NOTIFY telemetryChanged)
    Q_PROPERTY(qint16 value READ value NOTIFY telemetryChanged)
    Q_PROPERTY(quint64 acceptedCount READ acceptedCount NOTIFY telemetryChanged)
    Q_PROPERTY(quint64 droppedCount READ droppedCount NOTIFY telemetryChanged)
    Q_PROPERTY(quint64 crcRejects READ crcRejects NOTIFY telemetryChanged)
    Q_PROPERTY(bool crcValid READ crcValid NOTIFY telemetryChanged)

public:
    explicit TelemetryBridge(QObject* parent = nullptr);

    quint16 seqId() const noexcept { return seq_id_; }
    quint64 timestampUs() const noexcept { return timestamp_us_; }
    qint16 value() const noexcept { return value_; }
    quint64 acceptedCount() const noexcept { return accepted_count_; }
    quint64 droppedCount() const noexcept { return dropped_count_; }
    quint64 crcRejects() const noexcept { return crc_rejects_; }
    bool crcValid() const noexcept { return crc_valid_; }

public slots:
    void onFrameReceived(quint16 seq_id, quint64 timestamp_us, qint16 value,
                         quint64 accepted_count, quint64 dropped_count,
                         quint64 crc_rejects);
    void onCrcRejectsUpdated(quint64 crc_rejects);

signals:
    void telemetryChanged();

private:
    quint16 seq_id_{0};
    quint64 timestamp_us_{0};
    qint16 value_{0};
    quint64 accepted_count_{0};
    quint64 dropped_count_{0};
    quint64 crc_rejects_{0};
    bool crc_valid_{false};
};

} // namespace fia_hmi