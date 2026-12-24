# System Architecture — STM32H7 ↔ CM4 Deterministic Telemetry Link

## 1. End-to-End Flow

```mermaid
flowchart TD
  subgraph H7["STM32H7 · Cortex-M7 Firmware"]
    direction LR
    RXBUF["s_rx_dma_buf[640]<br/>32B aligned"] --> INV["SCB_InvalidateDCache_by_Addr()"]
    INV --> POLL["fia_uart_dma_poll_rx()<br/>NDTR ring read"]
    POLL --> PACK["fia_pack_wire_frame()<br/>10B BE + CRC16-CCITT"]
    PACK --> CLN["SCB_CleanDCache_by_Addr()"]
    CLN --> CB["extern C mcu_rx_callback()"]
  end

  WIRE_TX["UART TX · 921.6kbps+ · 10B big-endian frames"]
  WIRE_RX["UART RX · DMA / line fault recovery"]

  subgraph CM4_T["CM4 · Linux C++17 Transport"]
    direction LR
    IO["IByteSource<br/>termios + poll()"] --> PARSE["UartFrameParser FSM<br/>Resync · Collect · Overflow"]
    PARSE --> CRC["CRC16-CCITT Check<br/>0x1021, init 0xFFFF"]
    CRC --> Q["FrameQueue<br/>bounded, TSAN-clean"]
  end

  subgraph CM4_HMI["CM4 · Qt6 / QML HMI"]
    direction LR
    TB["TelemetryBridge"] --> QML["QML Scene<br/>offscreen & KMS"]
    QML --> GATE["&gt;125k frames/s TSAN<br/>deterministic teardown"]
  end

  CB --> WIRE_TX --> IO
  IO --> WIRE_RX --> RXBUF
  Q --> TB