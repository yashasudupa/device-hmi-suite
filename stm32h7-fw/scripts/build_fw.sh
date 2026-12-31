#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
FW_DIR="${ROOT_DIR}/stm32h7-fw"
SDK_DIR="${ROOT_DIR}/stm32-sdk-real"
OUT_DIR="${FW_DIR}/build/fw"
HAL_SRC="${SDK_DIR}/stm32h7xx-hal-driver/Src"

mkdir -p "${OUT_DIR}/hal"

CFLAGS=(
  -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard
  -DSTM32H753xx
  -I"${FW_DIR}/inc"
  -I"${FW_DIR}/cfg"
  -I"${SDK_DIR}/stm32h7xx-hal-driver/Inc"
  -I"${SDK_DIR}/cmsis-device-h7/Include"
  -I"${SDK_DIR}/CMSIS_5/CMSIS/Core/Include"
  -Wall -Wextra -Wpedantic -Werror
)

arm-none-eabi-gcc "${CFLAGS[@]}" -x assembler-with-cpp -c \
  "${SDK_DIR}/cmsis-device-h7/Source/Templates/gcc/startup_stm32h753xx.s" \
  -o "${OUT_DIR}/startup_stm32h753xx.o"

for src in \
  "${SDK_DIR}/cmsis-device-h7/Source/Templates/system_stm32h7xx.c" \
  "${FW_DIR}/src/main.c" \
  "${FW_DIR}/src/uart_dma_link.c" \
  "${FW_DIR}/src/fw_bindings.c" \
  "${FW_DIR}/src/fw_rx_framing.c" \
  "${FW_DIR}/src/stm32h7xx_it.c"
do
  obj="${OUT_DIR}/$(basename "${src%.c}.o")"
  arm-none-eabi-gcc "${CFLAGS[@]}" -c "${src}" -o "${obj}"
done

for src in \
  stm32h7xx_hal.c \
  stm32h7xx_hal_cortex.c \
  stm32h7xx_hal_dma.c \
  stm32h7xx_hal_dma_ex.c \
  stm32h7xx_hal_gpio.c \
  stm32h7xx_hal_rcc.c \
  stm32h7xx_hal_rcc_ex.c \
  stm32h7xx_hal_uart.c \
  stm32h7xx_hal_uart_ex.c
do
  arm-none-eabi-gcc "${CFLAGS[@]}" -c "${HAL_SRC}/${src}" -o "${OUT_DIR}/hal/${src%.c}.o"
done

arm-none-eabi-gcc \
  -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard \
  -specs=nano.specs -specs=nosys.specs \
  -Wl,--gc-sections -Wl,-Map="${OUT_DIR}/fia_fw.map" \
  -T "${FW_DIR}/ld/STM32H753xx_FLASH.ld" \
  "${OUT_DIR}/main.o" \
  "${OUT_DIR}/uart_dma_link.o" \
  "${OUT_DIR}/fw_bindings.o" \
  "${OUT_DIR}/fw_rx_framing.o" \
  "${OUT_DIR}/stm32h7xx_it.o" \
  "${OUT_DIR}/startup_stm32h753xx.o" \
  "${OUT_DIR}/system_stm32h7xx.o" \
  "${OUT_DIR}/hal/"*.o \
  -o "${OUT_DIR}/fia_fw.elf"

arm-none-eabi-objcopy -O binary "${OUT_DIR}/fia_fw.elf" "${OUT_DIR}/fia_fw.bin"
arm-none-eabi-size -A "${OUT_DIR}/fia_fw.elf"
arm-none-eabi-nm -S "${OUT_DIR}/fia_fw.elf" | grep -E 's_rx_dma_buf|hdma_usart3_rx'