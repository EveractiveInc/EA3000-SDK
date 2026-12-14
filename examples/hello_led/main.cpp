/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

/**
 * hello_led — EA3000M-915-DK blink LED on GPIO15 every ~30 s.
 *
 * Idle uses deep sleep with eFlash off. Call use_ram_vectors() so the timer
 * ISR can wake with flash off. Supercap charging is enabled (16 mA).
 *
 * Debug builds (BUILD_TYPE=Debug) enable SWD ring-buffer trace — see
 * docs/debugging.md and `ea3000-flash trace`.
 */
#include "board/ea3000m_915_dk_devkit.hpp"
#include "board/ea3000m_915_dk_runtime.hpp"
#include "chip/ea3000_chip.hpp"
#include "trace.h"

int main()
{
    ea3000m_915_dk::use_ram_vectors();
    ea3000::chip_init();
    ea3000::scap_charge_enable(true);
    trace_init();
    ea3000m_915_dk::park_gpios_for_sleep();
#ifndef DEBUG
    ea3000m_915_dk::minimize_sram_power();
#endif
    ea3000m_915_dk::init_led();

    trace_log("hello_led start");

    while (true)
    {
        ea3000m_915_dk::blink_led(1, 100, 29900);
        trace_log("blink");
    }
}
