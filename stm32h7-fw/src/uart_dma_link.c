#include "uart_dma_link.h"
#include "stm32h7xx_hal.h"

extern UART_HandleTypeDef huart3;
extern DMA_HandleTypeDef hdma_usart3_rx;
extern DMA_HandleTypeDef hdma_usart3_tx;

/* 32-byte aligned to match Cortex-M7 D-Cache line boundaries */
__attribute__((aligned(32))) static uint8_t s_rx_dma_buf[FIA_DMA_RX_BUF_BYTES];
__attribute__((aligned(32))) static uint8_t s_tx_frame_buf[32];

static volatile size_t s_rx_last_pos = 0U;
static volatile uint32_t s_tx_busy = 0U;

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