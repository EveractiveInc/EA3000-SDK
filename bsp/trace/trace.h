/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

#ifndef __TRACE_H__
#define __TRACE_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Trace descriptor — polled over SWD by ea3000-flash trace */
struct trace_s
{
    volatile uint32_t head;
    volatile uint32_t tail;
    volatile uint32_t reset;
    volatile uint32_t magic;
    volatile uint32_t size;
    volatile uint32_t *buffer;
};

#ifndef TRACE_ENABLED
#define TRACE_ENABLED 0
#endif

#if TRACE_ENABLED
/* Power-of-two word count. Keep modest — hello_* minimize SRAM to ~4 KiB. */
#define TRACE_SIZE 256

enum trace_e
{
    TRACE_NORMAL,
    TRACE_OVERFLOW,
    TRACE_FATAL,
    TRACE_TYPE_MAX
};

void trace_init(void);
void trace_log(const char *fmt, ...);
void trace_log_str(const char *fmt);
int trace_printf(const char *fmt, ...);

#else

static inline void trace_init(void) {}
#define trace_log(a, ...) ((void)0)
#define trace_log_str(a) ((void)0)
#define trace_printf(a, ...) (0)

#endif

#ifdef __cplusplus
}
#endif

#endif
