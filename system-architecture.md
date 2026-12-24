# System Architecture — STM32H7 ↔ CM4 Deterministic Telemetry Link

## 1. End-to-End Block Diagram

```mermaid
flowchart LR
  subgraph H7["STM32H7 (Cortex-M7 Firmware)"]
    direction TB
    RXBUF["s_rx_dma_buf[640] (32B aligned)"]
    INV["SCB_InvalidateDCache_by_Addr()"]
    POLL["fia_uart_dma_poll_rx()"]
    PACK["fia_pack_wire_frame() + CRC16"]
    CLN["SCB_CleanDCache_by_Addr()"]
    CB["extern C mcu_rx_callback()"]
    RXBUF --> INV --> POLL --> PACK --> CLN --> CB
  end

  subgraph WIRE["UART Link (921.6kbps+)"]
    direction TB
    TX["TX: 10B big-endian"]
    RX["RX: UART/DMA"]
  end

  subgraph CM4_T["CM4 (Linux / C++17 Transport)"]
    direction TB
    IO["IByteSource (termios + poll)"]
    PARSE["UartFrameParser (FSM)"]
    CRC["CRC16-CCITT (0x1021, 0xFFFF)"]
    Q["FrameQueue (bounded, TSAN)"]
    IO --> PARSE --> CRC --> Q
  end

  subgraph CM4_HMI["CM4 Qt6 / HMI"]
    direction TB
    TB["TelemetryBridge"]
    QML["QML / offscreen & KMS"]
    PERF[">125k frames/s host TSAN · deterministic teardown"]
    TB --> QML --> PERF
  end

  CLN --> TX --> IO
  IO --> RX --> RXBUF
  Q --> TB