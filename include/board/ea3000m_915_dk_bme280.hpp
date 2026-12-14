/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

#ifndef EA3000M_915_DK_BME280_HPP
#define EA3000M_915_DK_BME280_HPP

#include "bme280.hpp"
#include "chip/ea3000_chip.hpp"

namespace ea3000m_915_dk
{

inline void bme280_select()
{
    ea3000::spi0_cs_assert();
}

inline void bme280_deselect()
{
    ea3000::spi0_cs_deassert();
}

/* NTTP reference requires an object with static storage duration. */
inline ea3000::Spi0Bus g_spi0_bus{};

using Bme280 = bme280<g_spi0_bus, bme280_select, bme280_deselect>;

inline Bme280 &bme280_sensor()
{
    static Bme280 sensor;
    return sensor;
}

inline void bme280_init()
{
    /* BME280 is powered from the 1.8 V load rail (chip_init leaves it off). */
    ea3000::load_rail_enable(true);
    /* chip_init() parks the CPU on 16 kHz XTAL; SPI needs the 1 MHz FLL. */
    ea3000::clk_run_from_fll();
    ea3000::spi0_init();
    Bme280 &sensor = bme280_sensor();
    sensor.reset();
    ea3000::sleep_ms(Bme280::BME280_RESET_MS);
    sensor.init(true);
    ea3000::sleep_ms(Bme280::BME280_INIT_MS);
}

inline void bme280_read(uint16_t *temperature, uint16_t *humidity, uint16_t *pressure)
{
    /* Forced mode: one shot per call (calib already loaded in bme280_init). */
    Bme280 &sensor = bme280_sensor();
    sensor.measure(true);
    ea3000::sleep_ms(Bme280::BME280_INIT_MS);
    *temperature = 0;
    *humidity = 0;
    *pressure = 0;
    sensor.read(temperature, humidity, pressure);
}

} // namespace ea3000m_915_dk

#endif
