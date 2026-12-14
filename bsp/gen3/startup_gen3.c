/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

#include <stdint.h>
#include "trace.h"


// ----------------------------------------------------------------------------
// Default exception handlers. Override the ones here by defining your own
// handler routines in your application code.
// ----------------------------------------------------------------------------

// Weak definitions of C handlers
void Default_Handler(void)           __attribute__ ((weak, interrupt("IRQ")));
void Reset_Handler(void);
void NMI_Handler(void)               __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void HardFault_Handler(void)         __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void SVC_Handler(void)               __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void PendSV_Handler(void)            __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void SysTick_Handler(void)           __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void timer0_isr0(void)               __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void timer1_isr0(void)               __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void timer2_isr0(void)               __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void timer3_isr0(void)               __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void uart0_isr0(void)                __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void spi0_isr0(void)                 __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void spi1_isr0(void)                 __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void pmu0_isr0(void)                 __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void wakeup1_isr0(void)              __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void gpio0_isr0(void)                __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void gpio0_isr1(void)                __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void gpio0_isr2(void)                __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void gpio0_isr3(void)                __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void fll0_isr0(void)                 __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));
void spi_slv0_isr0(void)             __attribute__ ((weak, interrupt("IRQ"), alias("Default_Handler")));

extern unsigned int __stack;
struct trace_s __attribute__((weak)) _trace;
extern struct trace_s _trace;
typedef void (* pHandler)(void);

// The vector table.
__attribute__ ((section(".isr_vector"),used,weak))
pHandler __isr_vectors[] =
{
    (pHandler)((uint32_t) &__stack),          // The initial stack pointer
    Reset_Handler,                            // The reset handler
    NMI_Handler,                              // The NMI handler
    HardFault_Handler,                        // The hard fault handler
    0,                                        // Simulation Port Base
    (pHandler) 0x99999999,
    (pHandler) &_trace,                       // Reserved
    (pHandler) 0x88888888,                    // Reserved
    0,                                        // Reserved
    0,                                        // Reserved
    0,                                        // Reserved
    SVC_Handler,                              // SVCall handler
    0,                                        // Reserved
    0,                                        // Reserved
    PendSV_Handler,                           // The PendSV handler
    SysTick_Handler,                          // The SysTick handler

    // ----------------------------------------------------------------------
    // DEVICE vectors
    // Naming convention: device{instance}_irs{number}
    // For example, there are multiple timer instances with a single interrupt each; therefore timerX_isr0
    //              there is a single GPIO instance that sources multiple interrupts; therefore gpio0_isrX
    timer0_isr0,
    timer1_isr0,
    timer2_isr0,
    timer3_isr0,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    uart0_isr0,
    Default_Handler,
    spi0_isr0,
    spi1_isr0,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    Default_Handler,
    pmu0_isr0,
    Default_Handler,
    Default_Handler,
    gpio0_isr0,
    gpio0_isr1,
    gpio0_isr2,
    gpio0_isr3,
    wakeup1_isr0,
    fll0_isr0,
    Default_Handler,
    Default_Handler,
    spi_slv0_isr0
};


extern void _start(void) __attribute__((weak,noreturn));

__attribute__ ((naked,weak,noreturn))
void Reset_Handler (void)
{
    _start ();
}

// ----------------------------------------------------------------------------
// Processor ends up here if an unexpected interrupt occurs or a specific
// handler is not present in the application code.

__attribute__ ((weak,interrupt("IRQ")))
void Default_Handler(void)
{
    while (1)
    {
    }
}
