#include "fw_rx_framing.h"
#include <string.h>

#define FIA_RING_SIZE 2048U /* Power-of-two SPSC byte buffer */
#define FIA_RING_MASK (FIA_RING_SIZE - 1U)
#define FIA_FQ_MASK   (FIA_FRAME_QUEUE_SZ - 1U)

extern UART_HandleTypeDef huart3;
extern uint8_t s_rx_dma_buf[];

#ifndef FIA_RX_DMA_BUF_LEN
#define FIA_RX_DMA_BUF_LEN 640U
#endif

typedef struct {
    uint8_t buf[FIA_RING_SIZE];
    volatile uint32_t head;
    volatile uint32_t tail;
} fia_byte_spsc_t;

typedef struct {
    fia_telemetry_frame_t frames[FIA_FRAME_QUEUE_SZ];
    volatile uint32_t head;
    volatile uint32_t tail;
} fia_frame_spsc_t;

static fia_byte_spsc_t s_byte_ring;
static fia_frame_spsc_t s_frame_q;
static fia_rx_stats_t s_stats;

static uint8_t s_parser_buf[FIA_FRAME_LEN];
static size_t s_parser_idx = 0U;

static uint16_t fia_crc16_ccitt(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFFU;
    for (size_t i = 0; i < len; ++i) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (int b = 0; b < 8; ++b) {
            crc = (crc & 0x8000U)
                      ? (uint16_t)((crc << 1) ^ 0x1021U)
                      : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

void fia_rx_framing_init(void)
{
    memset(&s_byte_ring, 0, sizeof(s_byte_ring));
    memset(&s_frame_q, 0, sizeof(s_frame_q));
    memset(&s_stats, 0, sizeof(s_stats));
    s_parser_idx = 0U;
}

/* Bounded, lock-free ISR/callback producer */
void mcu_rx_callback(const uint8_t *data, size_t len, void *user_ctx)
{
    (void)user_ctx;
    if (data == NULL || len == 0U) {
        return;
    }

    uint32_t head = s_byte_ring.head;
    const uint32_t tail = s_byte_ring.tail;

    for (size_t i = 0; i < len; ++i) {
        uint32_t next = (head + 1U) & FIA_RING_MASK;
        if (next == tail) {
            s_stats.ring_drops++;
            break;
        }
        s_byte_ring.buf[head] = data[i];
        head = next;
    }

    __DMB();
    s_byte_ring.head = head;
}

static void push_valid_frame(const uint8_t frame[FIA_FRAME_LEN])
{
    uint32_t head = s_frame_q.head;
    uint32_t next = (head + 1U) & FIA_FQ_MASK;
    if (next == s_frame_q.tail) {
        s_stats.frame_queue_drops++;
        return;
    }

    memcpy(s_frame_q.frames[head].bytes, frame, FIA_FRAME_LEN);
    s_frame_q.frames[head].timestamp_ms = HAL_GetTick();
    __DMB();
    s_frame_q.head = next;
    s_stats.valid_frames++;
}

/* Drain bytes -> 10-byte big-endian CRC16-CCITT frames (single consumer) */
size_t fia_rx_framing_drain(void)
{
    size_t produced = 0U;
    const uint32_t head = s_byte_ring.head;
    __DMB();
    uint32_t tail = s_byte_ring.tail;

    while (tail != head) {
        s_parser_buf[s_parser_idx++] = s_byte_ring.buf[tail];
        tail = (tail + 1U) & FIA_RING_MASK;

        if (s_parser_idx == FIA_FRAME_LEN) {
            const uint16_t expected_crc =
                (uint16_t)(((uint16_t)s_parser_buf[8] << 8) | s_parser_buf[9]);
            const uint16_t actual_crc = fia_crc16_ccitt(s_parser_buf, 8U);

            if (actual_crc == expected_crc) {
                push_valid_frame(s_parser_buf);
                produced++;
                s_parser_idx = 0U;
            } else {
                /* Resync by sliding 1 byte so framing recovers from noise/ORE */
                s_stats.crc_rejects++;
                memmove(s_parser_buf, s_parser_buf + 1U, FIA_FRAME_LEN - 1U);
                s_parser_idx = FIA_FRAME_LEN - 1U;
            }
        }
    }

    s_byte_ring.tail = tail;
    return produced;
}

int fia_frame_queue_pop(fia_telemetry_frame_t *out_frame)
{
    if (out_frame == NULL) {
        return 0;
    }

    const uint32_t tail = s_frame_q.tail;
    __DMB();
    if (tail == s_frame_q.head) {
        return 0;
    }

    *out_frame = s_frame_q.frames[tail];
    __DMB();
    s_frame_q.tail = (tail + 1U) & FIA_FQ_MASK;
    return 1;
}

void fia_rx_get_stats(fia_rx_stats_t *out_stats)
{
    if (out_stats != NULL) {
        *out_stats = s_stats;
    }
}

/*
HAL_StatusTypeDef fia_uart_dma_service_recovery(UART_HandleTypeDef *huart)
{
    if (huart == NULL) {
        return HAL_ERROR;
    }

    __HAL_UART_CLEAR_OREFLAG(huart);
    __HAL_UART_CLEAR_FEFLAG(huart);
    __HAL_UART_CLEAR_NEFLAG(huart);
    __HAL_UART_CLEAR_PEFLAG(huart);

    (void)HAL_UART_AbortReceive(huart);
    memset(s_rx_dma_buf, 0, FIA_RX_DMA_BUF_LEN);
    s_parser_idx = 0U;

    HAL_StatusTypeDef st = HAL_UART_Receive_DMA(huart, s_rx_dma_buf, FIA_RX_DMA_BUF_LEN);
    if (st == HAL_OK) {
        s_stats.recovery_count++;
    }
    return st;
}
*/

/*
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart == NULL || huart->Instance != USART3) {
        return;
    }

    s_stats.uart_errors++;
    s_stats.last_error_code = HAL_UART_GetError(huart);
    (void)fia_uart_dma_service_recovery(huart);
}
*/

/* In fw_rx_framing.c */
void fia_rx_framing_reset_parser(void)
{
    s_parser_idx = 0U;
}

void fia_rx_framing_on_uart_error(uint32_t error_code)
{
    s_stats.uart_errors++;
    s_stats.last_error_code = error_code;
    s_parser_idx = 0U;
}