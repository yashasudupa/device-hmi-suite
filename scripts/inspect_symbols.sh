#!/usr/bin/env bash
set -euo pipefail

ELF="${1:-stm32h7-fw/build/fw/fia_fw.elf}"
NM="${NM:-arm-none-eabi-nm}"
SIZE="${SIZE:-arm-none-eabi-size}"
OBJDUMP="${OBJDUMP:-arm-none-eabi-objdump}"

if [[ ! -f "$ELF" ]]; then
  echo "ERROR: ELF not found at $ELF" >&2
  exit 1
fi

echo "=== Section Footprint ==="
"$SIZE" -A "$ELF"

echo "=== Key UART/DMA/IRQ Symbols ==="
"$NM" "$ELF" | grep -E 's_rx_dma_buf|USART3_IRQHandler|DMA1_Stream1_IRQHandler|mcu_rx_callback|HAL_UART_ErrorCallback'

echo "=== Verify s_rx_dma_buf is global BSS/DMA_BUF (B) at 0x30000000 ==="
"$NM" "$ELF" | grep -E '^30000000[[:space:]]+B[[:space:]]+s_rx_dma_buf$'

if [[ "${DUMP_DISASM:-0}" == "1" ]]; then
  echo "=== Disassembly Summary (.text headers) ==="
  "$OBJDUMP" -h "$ELF"
fi