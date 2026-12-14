/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

#include "trace.h"

#if TRACE_ENABLED

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cmsis_gcc.h"

/*
 * Circular buffer records (same layout as Gen3 embedded trace):
 *   hdr = 0x1959 << 16 | (nargs & 0xF) << 8 | len
 *   fmt string (byte-copied; flash literals are not always word-aligned)
 *   up to 4 uint32_t args
 */

uint32_t trace_buffer[TRACE_SIZE];
volatile struct trace_s _trace;

/* Format strings in flash are not always word-aligned. M0+ faults on an unaligned load. */
static void trace_store_fmt(uint32_t *index, const char *fmt, uint32_t len, uint32_t lenw)
{
    const uint8_t *bytes = (const uint8_t *)fmt;
    uint32_t n;

    for (n = 0; n < lenw; n++)
    {
        uint32_t word = 0;
        uint32_t k;
        for (k = 0; k < 4u; k++)
        {
            uint32_t off = n * 4u + k;
            if (off < len)
            {
                word |= (uint32_t)bytes[off] << (8u * k);
            }
        }
        trace_buffer[(*index) % TRACE_SIZE] = word;
        (*index)++;
    }
}

void trace_init(void)
{
    _trace.head = 0;
    _trace.tail = 0;
    _trace.reset = 1;
    _trace.magic = 0x12345678;
    _trace.buffer = trace_buffer;
    _trace.size = TRACE_SIZE;
}

void trace_log_str(const char *fmt)
{
    uint32_t nargs = 0;
    uint32_t len = 0;
    uint32_t lenw;
    uint32_t nw;
    uint32_t i;
    uint32_t free;
    uint32_t hdr;
    uint32_t primask_bit;

    if (_trace.reset < 2 && _trace.tail > 64)
    {
        return;
    }

    len = (uint32_t)strlen(fmt);
    if (len > 64)
    {
        len = 64;
    }
    lenw = (len + 3) / 4;
    nw = lenw + nargs + 1;
    hdr = (0x1959u << 16) + ((nargs & 0x0Fu) << 8) + len;

    primask_bit = __get_PRIMASK();
    __disable_irq();

    free = TRACE_SIZE - (_trace.tail - _trace.head);
    i = _trace.tail;
    if (free > (nw + 1))
    {
        trace_buffer[i % TRACE_SIZE] = hdr;
        i++;
        trace_store_fmt(&i, fmt, len, lenw);
    }
    else if (free > 1)
    {
        trace_buffer[i % TRACE_SIZE] =
            (0x1959u << 16) + ((TRACE_OVERFLOW & 0xFu) << 12);
        i++;
    }

    _trace.tail = i;
    __set_PRIMASK(primask_bit);
}

void trace_log(const char *fmt, ...)
{
    uint32_t nargs = 0;
    uint32_t len = 0;
    uint32_t lenw;
    uint32_t nw;
    uint32_t i;
    uint32_t free;
    uint32_t hdr;
    uint32_t primask_bit;

    if (_trace.reset < 2 && _trace.tail > 64)
    {
        return;
    }

    const char *s = fmt;
    while (*s && len < 64)
    {
        if (*s == '%' && nargs < 4)
        {
            nargs++;
        }
        len++;
        s++;
    }

    lenw = (len + 3) / 4;
    nw = lenw + nargs + 1;
    hdr = (0x1959u << 16) + ((nargs & 0x0Fu) << 8) + len;

    primask_bit = __get_PRIMASK();
    __disable_irq();

    free = TRACE_SIZE - (_trace.tail - _trace.head);
    i = _trace.tail;
    if (free > (nw + 1))
    {
        trace_buffer[i % TRACE_SIZE] = hdr;
        i++;
        trace_store_fmt(&i, fmt, len, lenw);

        va_list args;
        va_start(args, fmt);
        while (nargs--)
        {
            trace_buffer[i % TRACE_SIZE] = va_arg(args, uint32_t);
            i++;
        }
        va_end(args);
    }
    else if (free > 1)
    {
        trace_buffer[i % TRACE_SIZE] =
            (0x1959u << 16) + ((TRACE_OVERFLOW & 0xFu) << 12);
        i++;
    }

    _trace.tail = i;
    __set_PRIMASK(primask_bit);
}

int trace_printf(const char *fmt, ...)
{
    static char buf[64];
    va_list vl;
    va_start(vl, fmt);
    (void)vsnprintf(buf, sizeof(buf), fmt, vl);
    va_end(vl);
    trace_log_str(buf);
    return 0;
}

#endif /* TRACE_ENABLED */
