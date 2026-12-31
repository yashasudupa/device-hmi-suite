#include "stm32h7xx_hal.h"
#include "uart_dma_link.h"
#include "fw_bindings.h"
#include "fw_rx_framing.h"

#ifndef FIA_RX_DMA_BUF_LEN
#define FIA_RX_DMA_BUF_LEN 640U
#endif

extern UART_HandleTypeDef huart3;
extern uint8_t s_rx_dma_buf[];

static void on_valid_frame(const fia_telemetry_frame_t *frame)
{
    /* Hand off to telemetry sink / CM4 UART TX bridge */
    (void)frame;
}

int main(void)
{
    HAL_Init();
    /* SystemClock_Config();  // Ensure your clock tree is already called here or in startup */

    fia_mpu_config_ram_d2_dma();
    fia_rx_framing_init();

    if (fia_usart3_dma_init() != HAL_OK) {
        for (;;) {
        }
    }

    /* Arm initial RX DMA ring once; recovery only runs on errors via HAL_UART_ErrorCallback */
    (void)HAL_UART_Receive_DMA(&huart3, s_rx_dma_buf, FIA_RX_DMA_BUF_LEN);

    for (;;) {
        fia_uart_dma_poll_rx();      /* Feeds mcu_rx_callback() */
        (void)fia_rx_framing_drain(); /* Bytes -> 10-byte CRC16-CCITT queue */

        fia_telemetry_frame_t frame;
        while (fia_frame_queue_pop(&frame)) {
            on_valid_frame(&frame);
        }
    }
}