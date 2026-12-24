# System Architecture — STM32H7 ↔ CM4 Telemetry Link

## 1. End-to-End Flow

```mermaid
flowchart TD
  subgraph H7["MCU Subsystem (STM32H7)"]
    direction LR
    ACQ["Data Acquisition<br/>(USART3 DMA ring)"] --> SYNC["Memory Coherency<br/>(32B D-Cache sync)"] --> FRAMING["Packetization & Integrity<br/>(10B BE + CRC16-CCITT)"]
  end

  LINK["High-Speed Serial Bus<br/>(UART 921.6kbps+ TX/RX)"]

  subgraph CM4["Compute Module Transport (Linux)"]
    direction LR
    INGEST["Link Ingestion<br/>(termios + poll())"] --> VALIDATE["Framing & Integrity Check<br/>(FSM + 0x1021/0xFFFF)"] --> BUFFER["Thread-Safe Queue<br/>(bounded, TSAN-verified)"]
  end

  subgraph HMI["Operator Interface (Qt6)"]
    direction LR
    ADAPTER["State Bridge<br/>(TelemetryBridge)"] --> RENDER["UI Rendering<br/>(QML offscreen / KMS)"]
  end

  FRAMING --> LINK --> INGEST
  BUFFER --> ADAPTER

  %% Inter-subsystem & control-plane links
  SYNC -. "DMA status / IRQ" .-> ACQ
  ADAPTER -. "Control / ack frames" .-> INGEST
  INGEST -. "TX cmd / re-sync" .-> LINK
  LINK -. "RX fault / error frame" .-> SYNC

  %% Feedback & fault-recovery loops
  VALIDATE -. "CRC / framing fault feedback" .-> LINK
  BUFFER -. "Backpressure / watermark" .-> INGEST
  RENDER -. "Frame pacing / drop signal" .-> ADAPTER
  ACQ -. "ErrorCallback / DMA re-arm" .-> SYNC