/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

/**
 * hello_button — GPIO6 button wakes the EA3000 from deep sleep.
 *
 * The EA3000M-915-DK button is a normally-open SPST into U2, an SN74AUP1G17
 * non-inverting Schmitt buffer, so a press is a falling edge on GPIO6.
 * GPIO6 is also the address-strap LO pin. This example uses it only as the
 * button and does not read the strap.
 *
 * Between presses the core is in deep sleep with eFlash off. use_ram_vectors()
 * keeps the GPIO ISR in RAM so the edge can wake the chip.
 *
 * Release: LED blinks on each press.
 * Debug: the same, plus a trace_log line (`ea3000-flash trace --run-ram`).
 */
#include "board/ea3000m_915_dk_devkit.hpp"
#include "board/ea3000m_915_dk_runtime.hpp"
#include "chip/ea3000_chip.hpp"
#include "trace.h"

namespace
{

volatile bool g_pressed = false;

void on_button(void * /*ctx*/)
{
    g_pressed = true;
}

} // namespace

int main()
{
    ea3000m_915_dk::use_ram_vectors();
    ea3000::chip_init();
    trace_init();
    ea3000m_915_dk::park_gpios_for_sleep();
#ifndef DEBUG
    ea3000m_915_dk::minimize_sram_power();
#endif
    ea3000m_915_dk::init_led();

    constexpr ea3000::Pin k_button = ea3000::Pin::GPIO6;
    ea3000::gpio_subscribe(k_button, ea3000::GpioEdge::Falling, on_button, nullptr);

    trace_log("hello_button start");
    ea3000m_915_dk::blink_led(2);

    while (true)
    {
        g_pressed = false;
        ea3000::wait_for_event(ea3000::SleepMode::Deep, ea3000::FlashPolicy::PowerOff);
        if (!g_pressed)
        {
            continue;
        }
        trace_log("button");
        ea3000m_915_dk::blink_led(1, 150, 50);
    }
}
