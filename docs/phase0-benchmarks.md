# Phase 0 Benchmarks & Build Log

## 2026-12-31 — `build_all.sh` Baseline (`feat/ci-docker-cm4-stm32-pipeline`)
- **STM32H753 Firmware (`-Werror`):** Pass (`libc_nano.a` `nosys` stub warnings only)
  - Total (`size -A`): `89,728` B
  - Flash (`.isr_vector` + `.text` + `.init`/`.fini`/`.ARM.exidx`): `67,680` B (`.text`: `67,000` B)
  - AXI SRAM: `.data` `16` B, `.bss` `3,472` B (`hdma_usart3_rx` at `0x240000f8`, `0x78` B)
  - D2 SRAM (`.dma_buf`): `640` B (`30000000 B s_rx_dma_buf`)
  - DTCMRAM (`/_user_heap_stack`): `4,096` B
- **Key Symbols (`nm`):** `DMA1_Stream1_IRQHandler` (`08000ed8 T`), `USART3_IRQHandler` (`08000eec T`), `HAL_UART_ErrorCallback` (`0800034c T`), `mcu_rx_callback` (`08000c10 T`), `s_rx_dma_buf` (`30000000 B`)
- **shared-core (`ctest`):** `8/8` passed (`0.22s`, `test_fia_core`)
- **cm4-qt-hmi:** Skipped (`BUILD_HMI=0`)