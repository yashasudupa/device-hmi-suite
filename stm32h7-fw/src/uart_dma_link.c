#include "uart_dma_link.h"
#include "stm32h7xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

#define FIA_RX_DMA_BUF_LEN 640U
#define FIA_CACHE_LINE_BYTES 32U

extern UART_HandleTypeDef huart3;
extern DMA_HandleTypeDef hdma_usart3_rx;
extern DMA_HandleTypeDef hdma_usart3_tx;

/* 32-byte aligned to match Cortex-M7 D-Cache line boundaries */
__attribute__((aligned(FIA_CACHE_LINE_BYTES)))
__attribute__((section(".dma_buf"), aligned(32))) static uint8_t s_rx_dma_buf[FIA_DMA_RX_BUF_BYTES];
__attribute__((aligned(32))) static uint8_t s_tx_frame_buf[32];

static volatile size_t s_rx_last_pos = 0U;
static volatile uint32_t s_tx_busy = 0U;
static volatile uint32_t s_uart_error_count = 0U;
static volatile uint32_t s_last_uart_error_code = 0U;
static volatile bool s_rx_recovery_pending = false;

static void fia_reset_rx_parser_state(void) {
    s_rx_last_pos = 0U;
    /* Reset any partial-frame accumulator / framing FSM indices here. */
}

uint32_t fia_uart_get_error_count(void) {
    return s_uart_error_count;
}

uint32_t fia_uart_get_last_error_code(void) {
    return s_last_uart_error_code;
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
    if (huart == NULL || huart != &huart3) {
        return;
    }

    const uint32_t err = HAL_UART_GetError(huart);
    s_last_uart_error_code = err;
    s_uart_error_count++;

    /* Abort in-flight RX DMA without blocking or allocating in callback context. */
    (void)HAL_UART_AbortReceive_IT(huart);

    /* Reset ring-tracking indices and mark re-arming for the single-owner loop. */
    fia_reset_rx_parser_state();
    s_rx_recovery_pending = true;
}

HAL_StatusTypeDef fia_uart_dma_service_recovery(UART_HandleTypeDef *huart) {
    if (huart == NULL || huart != &huart3) {
        return HAL_ERROR;
    }

    if (!s_rx_recovery_pending) {
        return HAL_OK;
    }

    __disable_irq();
    s_rx_recovery_pending = false;
    s_rx_last_pos = 0U;
    __enable_irq();

    /* Keep cache invalidation strictly aligned to 32-byte Cortex-M7 D-Cache lines. */
    SCB_InvalidateDCache_by_Addr(
        (uint32_t *)s_rx_dma_buf,
        (int32_t)sizeof(s_rx_dma_buf));

    return HAL_UART_Receive_DMA(huart, s_rx_dma_buf, (uint16_t)FIA_RX_DMA_BUF_LEN);
}

static uint16_t fia_crc16_ccitt(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFFU;
    for (size_t i = 0U; i < len; ++i) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8U);
        for (int b = 0; b < 8; ++b) {
            if ((crc & 0x8000U) != 0U) {
                crc = (uint16_t)((crc << 1U) ^ 0x1021U);
            } else {
                crc = (uint16_t)(crc << 1U);
            }
        }
    }
    return crc;
}

static void fia_pack_wire_frame(uint8_t out[FIA_WIRE_FRAME_BYTES],
                                uint16_t seq_id,
                                uint32_t timestamp_us,
                                int16_t value) {
    const uint16_t uval = (uint16_t)value;

    out[0] = (uint8_t)((seq_id >> 8U) & 0xFFU);
    out[1] = (uint8_t)(seq_id & 0xFFU);

    out[2] = (uint8_t)((timestamp_us >> 24U) & 0xFFU);
    out[3] = (uint8_t)((timestamp_us >> 16U) & 0xFFU);
    out[4] = (uint8_t)((timestamp_us >> 8U) & 0xFFU);
    out[5] = (uint8_t)(timestamp_us & 0xFFU);

    out[6] = (uint8_t)((uval >> 8U) & 0xFFU);
    out[7] = (uint8_t)(uval & 0xFFU);

    const uint16_t crc = fia_crc16_ccitt(out, FIA_WIRE_FRAME_BYTES - 2U);
    out[8] = (uint8_t)((crc >> 8U) & 0xFFU);
    out[9] = (uint8_t)(crc & 0xFFU);
}

void fia_uart_dma_init(void) {
    s_rx_last_pos = 0U;
    s_tx_busy = 0U;
    (void)HAL_UART_Receive_DMA(&huart3, s_rx_dma_buf, FIA_DMA_RX_BUF_BYTES);
}

int fia_uart_dma_send_frame(uint16_t seq_id, uint32_t timestamp_us, int16_t value) {
    if (s_tx_busy != 0U) {
        return -1;
    }

    fia_pack_wire_frame(s_tx_frame_buf, seq_id, timestamp_us, value);
    SCB_CleanDCache_by_Addr((uint32_t*)s_tx_frame_buf, (int32_t)sizeof(s_tx_frame_buf));

    s_tx_busy = 1U;
    if (HAL_UART_Transmit_DMA(&huart3, s_tx_frame_buf, FIA_WIRE_FRAME_BYTES) != HAL_OK) {
        s_tx_busy = 0U;
        return -2;
    }
    return 0;
}

static void consume_rx_range(size_t start, size_t end) {
    static uint8_t s_frame_accum[FIA_WIRE_FRAME_BYTES];
    static size_t s_accum_len = 0U;

    const size_t len = end - start;
    if (len > 0U) {
        uint8_t* addr = &s_rx_dma_buf[start];
        const uintptr_t aligned_start = ((uintptr_t)addr) & ~((uintptr_t)31U);
        const size_t aligned_len =
            (((uintptr_t)addr + len + 31U) & ~((uintptr_t)31U)) - aligned_start;
        SCB_InvalidateDCache_by_Addr((uint32_t*)aligned_start, (int32_t)aligned_len);
    }

    for (size_t i = start; i < end; ++i) {
        s_frame_accum[s_accum_len++] = s_rx_dma_buf[i];
        if (s_accum_len == FIA_WIRE_FRAME_BYTES) {
            mcu_rx_callback(s_frame_accum, FIA_WIRE_FRAME_BYTES, NULL);
            s_accum_len = 0U;
        }
    }
}

void fia_uart_dma_poll_rx(void) {
    const size_t ndtr = __HAL_DMA_GET_COUNTER(&hdma_usart3_rx);
    size_t head = FIA_DMA_RX_BUF_BYTES - ndtr;
    if (head >= FIA_DMA_RX_BUF_BYTES) {
        head = 0U;
    }

    if (head == s_rx_last_pos) {
        return;
    }

    if (head > s_rx_last_pos) {
        consume_rx_range(s_rx_last_pos, head);
    } else {
        consume_rx_range(s_rx_last_pos, FIA_DMA_RX_BUF_BYTES);
        consume_rx_range(0U, head);
    }
    s_rx_last_pos = head;
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef* huart) {
    if (huart == &huart3) {
        s_tx_busy = 0U;
    }
}