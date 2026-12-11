#include <stdarg.h>
#include <stdio.h>

#ifndef CONSOLE_DIAGNOSTICS
#define CONSOLE_DIAGNOSTICS 0
#endif

#if !CONSOLE_DIAGNOSTICS
/*
 * Unattended builds must not reference the JTAG-UART write driver at all.
 * O_NONBLOCK is insufficient because Newlib may retry partial stdio writes.
 * These application-level definitions satisfy the linker before it extracts
 * the corresponding Newlib objects, turning diagnostics into true no-ops.
 */
int printf(const char *restrict format, ...)
{
    (void)format;
    return 0;
}

int puts(const char *text)
{
    (void)text;
    return 0;
}

int putchar(int character)
{
    return character;
}

int fputs(const char *restrict text, FILE *restrict stream)
{
    (void)text;
    (void)stream;
    return 0;
}
#endif
