#include <stddef.h>
#include <stdint.h>
#include "stm32h7xx_hal.h"

DMA_HandleTypeDef hdma_usart3_rx;

__attribute__((weak)) void mcu_rx_callback(const uint8_t *data, size_t len)
{
    (void)data;
    (void)len;
}