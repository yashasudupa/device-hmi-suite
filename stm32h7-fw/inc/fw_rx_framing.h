#ifndef FIA_RX_FRAMING_H
#define FIA_RX_FRAMING_H

#include <stddef.h>
#include <stdint.h>
#include "stm32h7xx_hal.h"
#include "uart_dma_link.h"

#define FIA_FRAME_LEN      10U
#define FIA_FRAME_QUEUE_SZ 64U /* Power-of-two capacity */

typedef struct {
    uint8_t bytes[FIA_FRAME_LEN];
    uint32_t timestamp_ms;
} fia_telemetry_frame_t;

typedef struct {
    uint32_t ring_drops;
    uint32_t crc_rejects;
    uint32_t frame_queue_drops;
    uint32_t valid_frames;
    uint32_t uart_errors;
    uint32_t recovery_count;
    uint32_t last_error_code;
} fia_rx_stats_t;

void fia_rx_framing_init(void);
//void mcu_rx_callback(const uint8_t *data, size_t len);
size_t fia_rx_framing_drain(void);

int fia_frame_queue_pop(fia_telemetry_frame_t *out_frame);
void fia_rx_get_stats(fia_rx_stats_t *out_stats);

/* Recovery hook called from HAL_UART_ErrorCallback */
HAL_StatusTypeDef fia_uart_dma_service_recovery(UART_HandleTypeDef *huart);

/* In fia_rx_framing.h */
void fia_rx_framing_on_uart_error(uint32_t error_code);
void fia_rx_framing_reset_parser(void);

#endif