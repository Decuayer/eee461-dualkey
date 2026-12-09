/*
 * DualKey - crt_min.c
 * Origin: own.
 * Purpose: minimal C runtime hooks for a bare-metal image linked with -nostartfiles.
 *          Entry is Reset_Handler (startup_stm32f103xb.s), not newlib's crt0 _start,
 *          so crt0 (which drags in exit() and the file-I/O syscall stubs) is not linked.
 *          newlib's __libc_init_array() still calls _init(); C code has no static
 *          constructors, so _init/_fini are empty. No syscalls are provided on purpose:
 *          any accidental printf/file I/O fails to link (no printf in firmware rule).
 */
void _init(void);
void _fini(void);

void _init(void)
{
}

void _fini(void)
{
}
