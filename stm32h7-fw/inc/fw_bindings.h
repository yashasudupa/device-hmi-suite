#ifndef FIA_FW_BINDINGS_H
#define FIA_FW_BINDINGS_H

#include <stddef.h>
#include <stdint.h>
#include "stm32h7xx_hal.h"
#include "uart_dma_link.h"

extern UART_HandleTypeDef huart3;
extern DMA_HandleTypeDef hdma_usart3_rx;

HAL_StatusTypeDef fia_usart3_dma_init(void);
//void mcu_rx_callback(const uint8_t *data, size_t len);
void fia_mpu_config_ram_d2_dma(void);
void fia_dcache_invalidate_aligned(const volatile void *addr, uint32_t len_bytes);

#endif