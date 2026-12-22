import QtQuick
import QtQuick.Controls

ApplicationWindow {
    id: root
    visible: true
    width: 640
    height: 360
    title: "CM4 Telemetry HMI"

    Column {
        anchors.centerIn: parent
        spacing: 12

        Text { text: "Seq: " + telemetryBridge.seqId; font.pixelSize: 24 }
        Text { text: "Timestamp (us): " + telemetryBridge.timestampUs; font.pixelSize: 18 }
        Text { text: "Value: " + telemetryBridge.value; font.pixelSize: 24 }
        Text { text: "Accepted: " + telemetryBridge.acceptedCount; font.pixelSize: 24 }
        Text { text: "Dropped: " + telemetryBridge.droppedCount; font.pixelSize: 18 }
        Text { text: "CRC valid: " + telemetryBridge.crcValid; font.pixelSize: 20 }
        Text { text: "CRC rejects: " + telemetryBridge.crcRejects; font.pixelSize: 18 }
    }
}