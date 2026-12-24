# System Architecture — STM32H7 ↔ CM4 Deterministic Telemetry Link

## 1. End-to-End Block Diagram

```svg
<svg xmlns="[http://www.w3.org/2000/svg](http://www.w3.org/2000/svg)" viewBox="0 0 960 280" width="960" height="280">
  <style>
    .box { fill: #f8fafc; stroke: #0f172a; stroke-width: 1.5; rx: 6; }
    .hdr { fill: #0f172a; }
    .hdr-txt { fill: #ffffff; font: bold 13px sans-serif; }
    .txt { fill: #0f172a; font: 12px monospace; }
    .lbl { fill: #334155; font: 11px sans-serif; }
    .arrow { stroke: #0f172a; stroke-width: 1.8; fill: none; marker-end: url(#m); }
  </style>
  <defs>
    <marker id="m" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#0f172a"/>
    </marker>
  </defs>

  <!-- STM32H7 -->
  <rect x="20" y="24" width="270" height="220" class="box"/>
  <rect x="20" y="24" width="270" height="30" class="hdr"/>
  <text x="34" y="44" class="hdr-txt">STM32H7 (Cortex-M7 Firmware)</text>
  <text x="34" y="82" class="txt">s_rx_dma_buf[640] (32B aligned)</text>
  <text x="34" y="108" class="txt">SCB_InvalidateDCache_by_Addr()</text>
  <text x="34" y="134" class="txt">fia_uart_dma_poll_rx()</text>
  <text x="34" y="160" class="txt">fia_pack_wire_frame() + CRC16</text>
  <text x="34" y="186" class="txt">SCB_CleanDCache_by_Addr()</text>
  <text x="34" y="216" class="lbl">extern "C" mcu_rx_callback()</text>

  <!-- Wire -->
  <line x1="290" y1="110" x2="380" y2="110" class="arrow"/>
  <text x="298" y="98" class="lbl">TX: 10B big-endian</text>
  <line x1="380" y1="160" x2="290" y2="160" class="arrow"/>
  <text x="298" y="180" class="lbl">RX: UART/DMA</text>

  <!-- CM4 Transport -->
  <rect x="380" y="24" width="270" height="220" class="box"/>
  <rect x="380" y="24" width="270" height="30" class="hdr"/>
  <text x="394" y="44" class="hdr-txt">CM4 (Linux / C++17 Transport)</text>
  <text x="394" y="82" class="txt">IByteSource (termios + poll)</text>
  <text x="394" y="108" class="txt">UartFrameParser (FSM)</text>
  <text x="394" y="134" class="txt">CRC16-CCITT (0x1021, 0xFFFF)</text>
  <text x="394" y="160" class="txt">FrameQueue (bounded, TSAN)</text>
  <text x="394" y="190" class="lbl">Adapter · State Machine · SPSC/MPSC</text>

  <!-- Qt6 HMI -->
  <line x1="650" y1="135" x2="710" y2="135" class="arrow"/>
  <rect x="710" y="24" width="230" height="220" class="box"/>
  <rect x="710" y="24" width="230" height="30" class="hdr"/>
  <text x="724" y="44" class="hdr-txt">CM4 Qt6 / HMI</text>
  <text x="724" y="82" class="txt">TelemetryBridge</text>
  <text x="724" y="108" class="txt">QML / offscreen &amp; KMS</text>
  <text x="724" y="144" class="lbl">&gt;125k frames/s host TSAN</text>
  <text x="724" y="168" class="lbl">Deterministic teardown</text>
</svg>