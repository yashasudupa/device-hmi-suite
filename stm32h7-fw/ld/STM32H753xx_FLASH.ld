ENTRY(Reset_Handler)

_estack = ORIGIN(RAM_D1) + LENGTH(RAM_D1);

MEMORY
{
  FLASH   (rx)  : ORIGIN = 0x08000000, LENGTH = 2048K
  RAM_D1  (rwx) : ORIGIN = 0x24000000, LENGTH = 512K
  RAM_D2  (rwx) : ORIGIN = 0x30000000, LENGTH = 288K
  RAM_D3  (rwx) : ORIGIN = 0x38000000, LENGTH = 64K
  DTCMRAM (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

SECTIONS
{
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector))
    . = ALIGN(4);
  } >FLASH

  .text :
  {
    . = ALIGN(4);
    *(.text)
    *(.text*)
    *(.rodata)
    *(.rodata*)
    . = ALIGN(4);
    _etext = .;
  } >FLASH

  _sidata = LOADADDR(.data);

  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data)
    *(.data*)
    . = ALIGN(4);
    _edata = .;
  } >RAM_D1 AT> FLASH

  .bss :
  {
    . = ALIGN(4);
    _sbss = .;
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
    __bss_end__ = _ebss;
  } >RAM_D1

  /* Dedicated DMA/D-Cache-aligned section if you place s_rx_dma_buf here. */
  .dma_buf (NOLOAD) :
  {
    . = ALIGN(32);
    *(.dma_buf)
    . = ALIGN(32);
  } >RAM_D2

  /_user_heap_stack :
  {
    . = ALIGN(8);
    PROVIDE(end = .);
    PROVIDE(_end = .);
    . = . + 0x1000;
    . = ALIGN(8);
  } >DTCMRAM
}