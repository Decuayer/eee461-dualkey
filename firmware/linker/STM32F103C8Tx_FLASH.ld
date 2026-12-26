/*
 * DualKey - linker script for STM32F103C8T6 (64 KB flash, 20 KB SRAM).
 * Origin: own (section layout follows the GNU Arm / STM32CubeIDE conventions
 *         expected by startup_stm32f103xb.s: _sidata/_sdata/_edata/_sbss/_ebss/_estack).
 * Purpose: place code below 0x0800F800 so flash pages 62/63 (user table A/B,
 *          proposal 6.2.1 and 7.4) are NEVER used by code; reserve a fixed stack.
 *
 * FLASH LENGTH is 62K on purpose: pages 62 (0x0800F800) and 63 (0x0800FC00) are
 * reserved for the user table. If code grows into them, the link fails.
 */

ENTRY(Reset_Handler)

_estack = ORIGIN(RAM) + LENGTH(RAM);   /* top of SRAM, full-descending stack */
_Min_Stack_Size = 0x800;               /* 2 KB, checked by the 0xA5 watermark (T-22) */
_Min_Heap_Size  = 0;                   /* no dynamic allocation anywhere */

MEMORY
{
  FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 62K
  USERTBL (r) : ORIGIN = 0x0800F800, LENGTH = 2K   /* pages 62/63, written by flash_hw only */
  RAM   (xrw) : ORIGIN = 0x20000000, LENGTH = 20K
}

/* Exported for flash_hw / user_store (do not hard-code addresses elsewhere). */
_user_page_a = ORIGIN(USERTBL);
_user_page_b = ORIGIN(USERTBL) + 0x400;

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
    *(.glue_7)
    *(.glue_7t)
    *(.eh_frame)
    KEEP (*(.init))
    KEEP (*(.fini))
    . = ALIGN(4);
    _etext = .;
  } >FLASH

  .rodata :
  {
    . = ALIGN(4);
    *(.rodata)
    *(.rodata*)
    . = ALIGN(4);
  } >FLASH

  .ARM.extab (READONLY) : { *(.ARM.extab* .gnu.linkonce.armextab.*) } >FLASH
  .ARM (READONLY) :
  {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } >FLASH

  .preinit_array (READONLY) :
  {
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array*))
    PROVIDE_HIDDEN (__preinit_array_end = .);
  } >FLASH
  .init_array (READONLY) :
  {
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array*))
    PROVIDE_HIDDEN (__init_array_end = .);
  } >FLASH
  .fini_array (READONLY) :
  {
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array*))
    PROVIDE_HIDDEN (__fini_array_end = .);
  } >FLASH

  _sidata = LOADADDR(.data);

  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data)
    *(.data*)
    *(.RamFunc)
    *(.RamFunc*)
    . = ALIGN(4);
    _edata = .;
  } >RAM AT> FLASH

  . = ALIGN(4);
  .bss :
  {
    _sbss = .;
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
    __bss_end__ = _ebss;
  } >RAM

  /* Stack reserve check (CubeIDE style): this NOLOAD section only proves that
   * .data + .bss + _Min_Stack_Size fit; the real stack grows down from _estack.
   * Everything from _end up to the stack pointer is free RAM and is filled with
   * 0xA5 at start-up for the stack watermark (T-22). `size -B` counts this
   * section as bss, so data + bss = static RAM + stack reserve. */
  ._user_stack (NOLOAD) :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >RAM

  .ARM.attributes 0 : { *(.ARM.attributes) }
}

