#pragma once

#include <stddef.h>
#include <stdint.h>
#include "stm32h7xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    FIA_WIRE_FRAME_BYTES = 10U,
    FIA_DMA_RX_SLOTS     = 64U,
    FIA_DMA_RX_BUF_BYTES = FIA_WIRE_FRAME_BYTES * FIA_DMA_RX_SLOTS
};

void fia_uart_dma_init(void);
int  fia_uart_dma_send_frame(uint16_t seq_id, uint32_t timestamp_us, int16_t value);
void fia_uart_dma_poll_rx(void);
HAL_StatusTypeDef fia_uart_dma_service_recovery(UART_HandleTypeDef *huart);

/* Shared C ABI contract linked against libfia_core.a */
void mcu_rx_callback(const uint8_t* frame, size_t len, void* user_ctx);

#ifdef __cplusplus
}
#endif