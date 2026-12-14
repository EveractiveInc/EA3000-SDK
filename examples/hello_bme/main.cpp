/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

/**
 * hello_bme — read BME280 or BME688 on SPI0 (EA3000M-915-DK).
 *
 * Chip ID 0xD0 selects the driver (0x60 BME280, 0x61 BME688). Samples
 * temperature / humidity / pressure each loop. LED blink rate shows whether
 * temperature is below or at/above 25 °C:
 *   <  25 °C → ~1 Hz blink
 *   >= 25 °C → ~0.5 Hz blink
 *
 * Period is enforced with deadline_arm/wait so SPI/measure time does not skew
 * the blink rate.
 *
 * Debug builds emit SWD trace lines with °C / RH% / hPa (see docs/debugging.md).
 */
#include "board/ea3000m_915_dk_bme.hpp"
#include "board/ea3000m_915_dk_devkit.hpp"
#include "chip/ea3000_chip.hpp"
#include "trace.h"

namespace
{

/* Both drivers return Kelvin in Q12.4: (T_C + 273.15) * 16. */
constexpr uint16_t k_temp_25c_q12_4 = static_cast<uint16_t>((25.0f + 273.15f) * 16.0f); /* 4770 */
constexpr int32_t k_kelvin_0c_q12_4 = 4370; /* 273.15 * 16 */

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
    /* SPI reclaim + load rail enable after GPIO park. Probes chip ID 0xD0. */
    ea3000m_915_dk::bme_init();
    ea3000m_915_dk::blink_led(2); /* startup indicator */
    /* trace_log stores pointers as integers; %s must be formatted on device. */
    trace_printf("hello_bme %s", ea3000m_915_dk::bme_name());

    uint32_t period_ms = 1000u;
    while (true)
    {
        ea3000::deadline_arm(period_ms);

        ea3000m_915_dk::led_on();
        ea3000::sleep_ms(20);
        ea3000m_915_dk::led_off();

        uint16_t temperature = 0;
        uint16_t humidity = 0;
        uint16_t pressure = 0;
        ea3000m_915_dk::bme_read(&temperature, &humidity, &pressure);

        /* Q12.4 K → °C (one decimal); Q8.8 → RH%; pressure already hPa.
         * Finger/breath: RH jumps in ~1 s; die temperature often lags many
         * seconds (package + PCB thermal mass) — that is expected, not a swap. */
        const int32_t t_cx10 =
            ((int32_t)temperature - k_kelvin_0c_q12_4) * 10 / 16;
        const int32_t t_whole = t_cx10 / 10;
        const uint32_t t_frac =
            (uint32_t)((t_cx10 >= 0 ? t_cx10 : -t_cx10) % 10);
        const uint32_t rh = (uint32_t)(humidity + 128u) >> 8; /* round */
        trace_log("bme %d.%uC %uRH %uhPa", (uint32_t)t_whole, t_frac, rh,
                  (uint32_t)pressure);

        period_ms = (temperature < k_temp_25c_q12_4) ? 1000u : 2000u;
        ea3000::deadline_wait();
    }
    return 0;
}
