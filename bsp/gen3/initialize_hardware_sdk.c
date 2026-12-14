/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

/**
 * Default newlib hardware init hooks for EA3000 SDK hello examples.
 */
#include "gen3.h"
#include "system_gen3.h"

extern unsigned int __isr_vectors[];

void __attribute__((weak)) __initialize_hardware_early(void)
{
    SystemInit();
    SCB->VTOR = (uint32_t)(&__isr_vectors);
}

void __attribute__((weak)) __initialize_hardware(void)
{
    SystemCoreClockUpdate();
}
