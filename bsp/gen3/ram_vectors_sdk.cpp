/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

/**
 * Minimal RAM vector table for SDK hello examples.
 *
 * Device IRQs that must run with eFlash off point at RAM handlers provided by
 * libsoc_ea3000 (ea3000_ram_power.cpp). Do not define those handlers here —
 * weak stubs would prevent the linker from pulling the strong copies from the
 * static library.
 */
#include <stdint.h>

extern "C"
{

void Default_Handler(void);

void NMI_Handler(void) __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler(void) __attribute__((weak, alias("Default_Handler")));
void SVC_Handler(void) __attribute__((weak, alias("Default_Handler")));
void PendSV_Handler(void) __attribute__((weak, alias("Default_Handler")));
void SysTick_Handler(void) __attribute__((weak, alias("Default_Handler")));
void Reset_Handler(void);

void ram_timer0_isr0(void);
void ram_wakeup1_isr0(void);
void ram_gpio0_isr0(void);

extern unsigned int __stack;

struct trace_s
{
    volatile uint32_t head;
    volatile uint32_t tail;
    volatile uint32_t reset;
    volatile uint32_t magic;
    volatile uint32_t size;
    volatile uint32_t *buffer;
};

struct trace_s __attribute__((weak)) _trace;

typedef void (*pHandler)(void);

void Default_Handler(void)
{
    for (;;)
    {
    }
}

__attribute__((section(".isr_vector_ram"), used))
pHandler __isr_vectors_ram[] = {
    (pHandler)((uint32_t)&__stack),
    Reset_Handler,
    NMI_Handler,
    HardFault_Handler,
    0,
    (pHandler)0x99999999,
    (pHandler)&_trace,
    (pHandler)0x88888888,
    0,
    0,
    0,
    SVC_Handler,
    0,
    0,
    PendSV_Handler,
    SysTick_Handler,

    /* DEVICE vectors — match startup_gen3.c RAM vector layout */
    ram_timer0_isr0,
    Default_Handler, /* timer1 */
    Default_Handler, /* timer2 */
    Default_Handler, /* timer3 */
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler, /* uart0 */
    Default_Handler,
    Default_Handler, /* spi0 */
    Default_Handler, /* spi1 */
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler, /* pmu0 */
    Default_Handler,
    Default_Handler,
    ram_gpio0_isr0, /* gpio0_0 */
    Default_Handler, /* gpio0_1 */
    Default_Handler, /* gpio0_2 */
    Default_Handler, /* gpio0_3 */
    ram_wakeup1_isr0,
    Default_Handler, /* fll0 */
    Default_Handler,
    Default_Handler,
    Default_Handler, /* spi_slv0 */
};

} // extern "C"
