#include <stddef.h>
#include <stdint.h>
#include "stm32h7xx_hal.h"

#ifndef FIA_USART3_BAUD
#define FIA_USART3_BAUD 921600U
#endif

#ifndef FIA_USART3_DMA_STREAM
#define FIA_USART3_DMA_STREAM DMA1_Stream1
#endif

#ifndef FIA_USART3_DMA_IRQn
#define FIA_USART3_DMA_IRQn DMA1_Stream1_IRQn
#endif

UART_HandleTypeDef huart3;
DMA_HandleTypeDef hdma_usart3_rx;

/* Provided by uart_dma_link.c / your .dma_buf section */
extern uint8_t s_rx_dma_buf[];
extern const size_t s_rx_dma_buf_len; /* or define FIA_RX_DMA_BUF_LEN 640U */

__attribute__((weak)) void mcu_rx_callback(const uint8_t *data, size_t len)
{
    (void)data;
    (void)len;
}

HAL_StatusTypeDef fia_usart3_dma_init(void)
{
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_USART3_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();

    /* PD8 = USART3_TX, PD9 = USART3_RX (AF7) — verify against your schematic */
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOD, &gpio);

    hdma_usart3_rx.Instance = FIA_USART3_DMA_STREAM;
    hdma_usart3_rx.Init.Request = DMA_REQUEST_USART3_RX;
    hdma_usart3_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_usart3_rx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart3_rx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart3_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart3_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    /* Circular matches continuous DMA ring polling; switch to NORMAL if your poll re-arms explicitly */
    hdma_usart3_rx.Init.Mode = DMA_CIRCULAR;
    hdma_usart3_rx.Init.Priority = DMA_PRIORITY_HIGH;
    hdma_usart3_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;

    if (HAL_DMA_Init(&hdma_usart3_rx) != HAL_OK) {
        return HAL_ERROR;
    }

    huart3.Instance = USART3;
    huart3.Init.BaudRate = FIA_USART3_BAUD;
    huart3.Init.WordLength = UART_WORDLENGTH_8B;
    huart3.Init.StopBits = UART_STOPBITS_1;
    huart3.Init.Parity = UART_PARITY_NONE;
    huart3.Init.Mode = UART_MODE_TX_RX;
    huart3.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart3.Init.OverSampling = UART_OVERSAMPLING_16;
    huart3.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    huart3.Init.ClockPrescaler = UART_PRESCALER_DIV1;

    __HAL_LINKDMA(&huart3, hdmarx, hdma_usart3_rx);

    if (HAL_UART_Init(&huart3) != HAL_OK) {
        return HAL_ERROR;
    }

#if defined(HAL_UARTEx_DisableFifoMode)
    (void)HAL_UARTEx_DisableFifoMode(&huart3);
#endif

    __HAL_LINKDMA(&huart3, hdmarx, hdma_usart3_rx);

    if (HAL_UART_Init(&huart3) != HAL_OK) {
        return HAL_ERROR;
    }

    HAL_NVIC_SetPriority(FIA_USART3_DMA_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(FIA_USART3_DMA_IRQn);

    HAL_NVIC_SetPriority(USART3_IRQn, 5, 1);
    HAL_NVIC_EnableIRQ(USART3_IRQn);

    return HAL_OK;
}

void fia_mpu_config_ram_d2_dma(void)
{
    MPU_Region_InitTypeDef mpu = {0};

    HAL_MPU_Disable();

    /* Region 0: RAM_D2 256KB at 0x30000000 - Normal, Non-cacheable for DMA safety */
    mpu.Enable = MPU_REGION_ENABLE;
    mpu.Number = MPU_REGION_NUMBER0;
    mpu.BaseAddress = 0x30000000UL;
    mpu.Size = MPU_REGION_SIZE_256KB;
    mpu.SubRegionDisable = 0x00U;
    mpu.TypeExtField = MPU_TEX_LEVEL1;
    mpu.AccessPermission = MPU_REGION_FULL_ACCESS;
    mpu.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
    mpu.IsShareable = MPU_ACCESS_SHAREABLE;
    mpu.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
    mpu.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;

    HAL_MPU_ConfigRegion(&mpu);
    HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}

/* Use only if your MPU marks 0x30000000 as cacheable */
void fia_dcache_invalidate_aligned(const volatile void *addr, uint32_t len_bytes)
{
    uintptr_t start = (uintptr_t)addr & ~((uintptr_t)31U);
    uintptr_t end = (((uintptr_t)addr + len_bytes) + 31U) & ~((uintptr_t)31U);
    SCB_InvalidateDCache_by_Addr((uint32_t *)start, (int32_t)(end - start));
}