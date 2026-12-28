#include "stm32h7xx_hal.h"
#include "uart_dma_link.h"

UART_HandleTypeDef huart3;

int main(void)
{
    for (;;) {
        (void)fia_uart_dma_service_recovery(&huart3);
    }
}