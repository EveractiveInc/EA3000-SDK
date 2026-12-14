/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

#ifndef EA3000M_915_DK_DEVKIT_HPP
#define EA3000M_915_DK_DEVKIT_HPP

#include "board/ea3000m_915_dk_runtime.hpp"
#include "chip/ea3000_chip.hpp"

/**
 * EA3000M-915-DK board map (rev1).
 *
 *   LED              GPIO15, active high, R32 pull-down
 *   Button / addr LO GPIO6, U2 SN74AUP1G17 buffer (press = falling edge)
 *   Addr HI          GPIO7, R8 pull-up
 *   BME280 or BME688 SPI0 primary CS (GPIO1), chip ID 0x60 / 0x61
 *
 * Park leaves GPIO6, GPIO7, and GPIO14 (RF_SW1) undriven.
 * Holding the button at boot changes the GPIO6 strap reading.
 */
namespace ea3000m_915_dk
{

inline constexpr ea3000::Pin LED = ea3000::Pin::GPIO15;
inline constexpr ea3000::Pin ADDR_SEL_LO = ea3000::Pin::GPIO6;
inline constexpr ea3000::Pin ADDR_SEL_HI = ea3000::Pin::GPIO7;

/** Short-address presets indexed by (HI<<1 | LO) bootstrap bits when read as high=1. */
inline constexpr uint16_t PRESET_SHORT_ADDR[4] = {7, 1, 2, 3};

inline void init_led()
{
    ea3000::gpio_make_output(LED);
    ea3000::gpio_clear(LED);
}

inline void led_on() { ea3000::gpio_set(LED); }
inline void led_off() { ea3000::gpio_clear(LED); }

inline void blink_led(uint32_t num_blinks, uint32_t on_ms = 1, uint32_t off_ms = 250)
{
    for (; num_blinks > 0; --num_blinks)
    {
        led_on();
        ea3000::sleep_ms(on_ms);
        led_off();
        if (off_ms > 0)
        {
            ea3000::sleep_ms(off_ms);
        }
    }
}

inline void configure_addr_bootstraps()
{
    ea3000::gpio_make_input(ADDR_SEL_LO);
    ea3000::gpio_make_input(ADDR_SEL_HI);
}

inline uint8_t read_addr_bootstrap_index()
{
    uint8_t index = 0;
    if (ea3000::gpio_read(ADDR_SEL_LO))
    {
        index |= 0x01;
    }
    if (ea3000::gpio_read(ADDR_SEL_HI))
    {
        index |= 0x02;
    }
    return index;
}

inline uint16_t short_addr_from_bootstraps()
{
    const uint8_t index = read_addr_bootstrap_index();
    if (index < 4)
    {
        return PRESET_SHORT_ADDR[index];
    }
    return PRESET_SHORT_ADDR[0];
}

} // namespace ea3000m_915_dk

#endif
