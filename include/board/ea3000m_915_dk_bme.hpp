/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

#ifndef EA3000M_915_DK_BME_HPP
#define EA3000M_915_DK_BME_HPP

/**
 * EA3000M-915-DK environmental sensor on SPI0.
 *
 * The kit may be populated with a BME280 (chip ID 0x60) or a BME688 (0x61).
 * Both answer a SPI read of register 0xD0 before any BME688 page switch.
 */
#include "bme688.hpp"
#include "board/ea3000m_915_dk_bme280.hpp"
#include "trace.h"

namespace ea3000m_915_dk
{

enum class BmeKind : uint8_t
{
    None = 0,
    Bme280,
    Bme688,
};

inline constexpr uint8_t kBme280ChipId = 0x60;
inline constexpr uint8_t kBme688ChipId = 0x61;

using Bme688 = bme688<g_spi0_bus, bme280_select, bme280_deselect>;

inline Bme688 &bme688_sensor()
{
    static Bme688 sensor;
    return sensor;
}

inline BmeKind &bme_kind()
{
    static BmeKind kind = BmeKind::None;
    return kind;
}

inline const char *bme_name()
{
    switch (bme_kind())
    {
    case BmeKind::Bme280:
        return "bme280";
    case BmeKind::Bme688:
        return "bme688";
    case BmeKind::None:
        break;
    }
    return "none";
}

/** Raw SPI read of register 0xD0. Call after spi0_init(), before page switches. */
inline uint8_t bme_read_chip_id()
{
    uint8_t buf[2] = {static_cast<uint8_t>(0x80u | 0xD0u), 0};
    bme280_select();
    g_spi0_bus.exchange(buf, buf, sizeof(buf));
    bme280_deselect();
    return buf[1];
}

inline void bme_init()
{
    /* Sensor is powered from the 1.8 V load rail (chip_init leaves it off). */
    ea3000::load_rail_enable(true);
    /* chip_init() parks the CPU on the crystal; SPI needs the 1 MHz FLL. */
    ea3000::clk_run_from_fll();
    ea3000::spi0_init();

    const uint8_t id = bme_read_chip_id();
    if (id == kBme280ChipId)
    {
        bme_kind() = BmeKind::Bme280;
        Bme280 &sensor = bme280_sensor();
        sensor.reset();
        ea3000::sleep_ms(Bme280::BME280_RESET_MS);
        sensor.init(true);
        ea3000::sleep_ms(Bme280::BME280_INIT_MS);
    }
    else if (id == kBme688ChipId)
    {
        bme_kind() = BmeKind::Bme688;
        Bme688 &sensor = bme688_sensor();
        sensor.reset();
        ea3000::sleep_ms(Bme688::BME688_RESET_MS);
        sensor.init(true);
        ea3000::sleep_ms(Bme688::BME688_INIT_MS);
    }
    else
    {
        bme_kind() = BmeKind::None;
        trace_log("bme id=%u unknown", (uint32_t)id);
    }
}

inline void bme_read(uint16_t *temperature, uint16_t *humidity, uint16_t *pressure)
{
    *temperature = 0;
    *humidity = 0;
    *pressure = 0;

    switch (bme_kind())
    {
    case BmeKind::Bme280:
    {
        Bme280 &sensor = bme280_sensor();
        sensor.measure(true);
        ea3000::sleep_ms(Bme280::BME280_INIT_MS);
        sensor.read(temperature, humidity, pressure);
        break;
    }
    case BmeKind::Bme688:
    {
        Bme688 &sensor = bme688_sensor();
        sensor.measure(true);
        ea3000::sleep_ms(Bme688::BME688_INIT_MS);
        sensor.read(temperature, humidity, pressure);
        break;
    }
    case BmeKind::None:
        break;
    }
}

} // namespace ea3000m_915_dk

#endif
