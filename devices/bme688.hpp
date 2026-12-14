#ifndef __bme688_hpp_included__
#define __bme688_hpp_included__

/**
 * BME688 (BME68x) temperature / humidity / pressure over SPI.
 *
 * Register map and integer compensation follow the Bosch BME68x API.
 * Gas measurement stays off. Output units match devices/bme280.hpp:
 *   temperature  Kelvin Q12.4
 *   humidity     Q8.8 (%RH * 256)
 *   pressure     hPa
 *
 * SPI uses a 7-bit address plus a memory-page bit in register 0xF3 (SPI
 * address 0x73). Bit4 set selects addresses <= 0x7F; bit4 clear selects
 * addresses >= 0x80. Chip ID 0xD0 is on the high page, which is the
 * power-on default, so a raw 0xD0 read works before any page switch.
 */

#ifndef BME688_CHECK_CHIP_ID
#define BME688_CHECK_CHIP_ID false
#endif

#include <stdint.h>

template
<
    const auto& SPI,
    void SELECT(void),
    void DESELECT(void)
>
struct bme688
{
    static constexpr uint32_t BME688_RESET_MS = 10;
    static constexpr uint32_t BME688_INIT_MS = 10;

    enum mode_e
    {
        MODE_SLEEP = 0b00,
        MODE_FORCED = 0b01,
    };

    enum REGISTER_ADDR
    {
        REG_FIELD0 = 0x1D,
        REG_CTRL_GAS_0 = 0x70,
        REG_CTRL_GAS_1 = 0x71,
        REG_CTRL_HUM = 0x72,
        REG_CTRL_MEAS = 0x74,
        REG_CONFIG = 0x75,
        REG_COEFF1 = 0x8A,
        REG_CHIP_ID = 0xD0,
        REG_RESET = 0xE0,
        REG_COEFF2 = 0xE1,
        REG_MEM_PAGE = 0xF3,
    };

    enum SPI_CMD
    {
        SPI_WRITE_CMD = (0b0 << 7),
        SPI_READ_CMD = (0b1 << 7),
    };

    enum MISC_REG_VALS
    {
        SW_RESET_VAL = 0xB6,
        CTRL_OSRS_OVSMP_X1 = 0x01,
        /* ctrl_gas_0 bit3: heater off */
        CTRL_GAS_HEAT_OFF = 0x08,
        /* 0xF3 bit4: set = low addresses, clear = high addresses */
        MEM_PAGE_LOW_ADDR = 0x10,
        MEM_PAGE_HIGH_ADDR = 0x00,
        MEM_PAGE_MSK = 0x10,
        BME688_CHIP_ID = 0x61,
    };

    void reset(void)
    {
        _spi_write(REG_RESET, SW_RESET_VAL);
        /* Soft reset restores the power-on page. Re-read before the next access. */
        _mem_page = 0xFFu;
    }

    /* Sensor initialization after reset. pressure=true enables 1x pressure. */
    void init(bool pressure = false)
    {
#if (BME688_CHECK_CHIP_ID)
        (void)isAttached();
#endif
        _read_calib_data(pressure);
        _configure(MODE_FORCED, pressure);
    }

    /* Trigger one forced-mode conversion (calibration must already be loaded). */
    void measure(bool pressure = false)
    {
        _configure(MODE_FORCED, pressure);
    }

    /*
     * Blocking read of the latest field. Caller waits BME688_INIT_MS after
     * measure()/init() before calling this.
     */
    void read(uint16_t *const temperature, uint16_t *const humidity, uint16_t *const pressure)
    {
        uint8_t raw[1 + 10] = {};
        _spi_read(REG_FIELD0, raw, sizeof(raw));

        const uint32_t press_adc =
            ((uint32_t)raw[3] << 12) | ((uint32_t)raw[4] << 4) | ((uint32_t)raw[5] >> 4);
        const uint32_t temp_adc =
            ((uint32_t)raw[6] << 12) | ((uint32_t)raw[7] << 4) | ((uint32_t)raw[8] >> 4);
        const uint16_t hum_adc = (uint16_t)(((uint16_t)raw[9] << 8) | (uint16_t)raw[10]);

        /* Temperature first: humidity and pressure compensation use t_fine. */
        const uint16_t temp_q = _compensate_temperature(temp_adc);
        if (temperature != nullptr)
        {
            *temperature = temp_q;
        }
        if (humidity != nullptr)
        {
            *humidity = _compensate_humidity(hum_adc);
        }
        if (pressure != nullptr)
        {
            *pressure = _compensate_pressure(press_adc);
        }
    }

    bool isAttached(void)
    {
        uint8_t p_in[2] = {};
        _spi_read(REG_CHIP_ID, p_in, sizeof(p_in));
        return p_in[1] == BME688_CHIP_ID;
    }

private:
    uint16_t _par_t1 = 0;
    int16_t _par_t2 = 0;
    int8_t _par_t3 = 0;
    uint16_t _par_p1 = 0;
    int16_t _par_p2 = 0;
    int8_t _par_p3 = 0;
    int16_t _par_p4 = 0;
    int16_t _par_p5 = 0;
    int8_t _par_p6 = 0;
    int8_t _par_p7 = 0;
    int16_t _par_p8 = 0;
    int16_t _par_p9 = 0;
    uint8_t _par_p10 = 0;
    uint16_t _par_h1 = 0;
    uint16_t _par_h2 = 0;
    int8_t _par_h3 = 0;
    int8_t _par_h4 = 0;
    int8_t _par_h5 = 0;
    uint8_t _par_h6 = 0;
    int8_t _par_h7 = 0;
    int32_t _t_fine = 0;
    mutable uint8_t _mem_page = 0xFFu;

    void _configure(mode_e mode, bool pressure) const
    {
        /* Heater and gas conversion stay off. */
        _spi_write(REG_CTRL_GAS_0, CTRL_GAS_HEAT_OFF);
        _spi_write(REG_CTRL_GAS_1, 0x00);

        /* ctrl_hum takes effect on the following ctrl_meas write. */
        _spi_write(REG_CTRL_HUM, CTRL_OSRS_OVSMP_X1);

        uint8_t meas = (uint8_t)(CTRL_OSRS_OVSMP_X1 << 5);
        if (pressure)
        {
            meas = (uint8_t)(meas | (CTRL_OSRS_OVSMP_X1 << 2));
        }
        _spi_write(REG_CTRL_MEAS, meas);
        _spi_write(REG_CONFIG, 0x00);
        _spi_write(REG_CTRL_MEAS, (uint8_t)(meas | mode));
    }

    /* Bosch integer temperature, then Kelvin Q12.4 (same clamp as BME280). */
    uint16_t _compensate_temperature(uint32_t temp_adc)
    {
        const int32_t var1 = ((int32_t)temp_adc >> 3) - ((int32_t)_par_t1 << 1);
        const int32_t var2 = (var1 * (int32_t)_par_t2) >> 11;
        int32_t var3 = ((var1 >> 1) * (var1 >> 1)) >> 12;
        var3 = (var3 * ((int32_t)_par_t3 << 4)) >> 14;
        _t_fine = var2 + var3;

        const int16_t centi_c = (int16_t)(((_t_fine * 5) + 128) >> 8);
        int32_t temp = ((int32_t)centi_c * 16) / 100 + 4370;
        if (temp < 0x0E92)
        {
            temp = 0x0E92;
        }
        if (temp > 0x1662)
        {
            temp = 0x1662;
        }
        return (uint16_t)temp;
    }

    /* Bosch integer humidity (milli-%RH) scaled to Q8.8. */
    uint16_t _compensate_humidity(uint16_t hum_adc) const
    {
        const int32_t temp_scaled = ((_t_fine * 5) + 128) >> 8;
        const int32_t var1 = (int32_t)(hum_adc - (int32_t)((int32_t)_par_h1 * 16)) -
                             (((temp_scaled * (int32_t)_par_h3) / 100) >> 1);
        const int32_t var2 =
            ((int32_t)_par_h2 *
             (((temp_scaled * (int32_t)_par_h4) / 100) +
              (((temp_scaled * ((temp_scaled * (int32_t)_par_h5) / 100)) >> 6) / 100) +
              (int32_t)(1 << 14))) >>
            10;
        const int32_t var3 = var1 * var2;
        int32_t var4 = (int32_t)_par_h6 << 7;
        var4 = (var4 + ((temp_scaled * (int32_t)_par_h7) / 100)) >> 4;
        const int32_t var5 = ((var3 >> 14) * (var3 >> 14)) >> 10;
        const int32_t var6 = (var4 * var5) >> 1;
        int32_t calc_hum = (((var3 + var6) >> 10) * 1000) >> 12;
        if (calc_hum > 100000)
        {
            calc_hum = 100000;
        }
        else if (calc_hum < 0)
        {
            calc_hum = 0;
        }
        return (uint16_t)(((uint32_t)calc_hum * 256u + 500u) / 1000u);
    }

    /* Bosch integer pressure (Pa) scaled to hPa. */
    uint16_t _compensate_pressure(uint32_t pres_adc) const
    {
        const int32_t pres_ovf_check = 0x40000000;
        int32_t var1 = (_t_fine >> 1) - 64000;
        int32_t var2 = ((((var1 >> 2) * (var1 >> 2)) >> 11) * (int32_t)_par_p6) >> 2;
        var2 = var2 + ((var1 * (int32_t)_par_p5) << 1);
        var2 = (var2 >> 2) + ((int32_t)_par_p4 << 16);
        var1 = (((((var1 >> 2) * (var1 >> 2)) >> 13) * ((int32_t)_par_p3 << 5)) >> 3) +
               (((int32_t)_par_p2 * var1) >> 1);
        var1 = var1 >> 18;
        var1 = ((32768 + var1) * (int32_t)_par_p1) >> 15;
        if (var1 == 0)
        {
            return 300u;
        }

        int32_t pressure_comp = 1048576 - (int32_t)pres_adc;
        pressure_comp = (int32_t)((pressure_comp - (var2 >> 12)) * (uint32_t)3125);
        if (pressure_comp >= pres_ovf_check)
        {
            pressure_comp = (pressure_comp / var1) << 1;
        }
        else
        {
            pressure_comp = (pressure_comp << 1) / var1;
        }

        var1 = ((int32_t)_par_p9 * (int32_t)(((pressure_comp >> 3) * (pressure_comp >> 3)) >> 13)) >> 12;
        var2 = ((int32_t)(pressure_comp >> 2) * (int32_t)_par_p8) >> 13;
        const int32_t var3 = ((int32_t)(pressure_comp >> 8) * (int32_t)(pressure_comp >> 8) *
                              (int32_t)(pressure_comp >> 8) * (int32_t)_par_p10) >>
                             17;
        pressure_comp = pressure_comp + ((var1 + var2 + var3 + ((int32_t)_par_p7 << 7)) >> 4);
        if (pressure_comp < 30000)
        {
            pressure_comp = 30000;
        }
        else if (pressure_comp > 110000)
        {
            pressure_comp = 110000;
        }
        return (uint16_t)((uint32_t)pressure_comp / 100u);
    }

    void _sync_mem_page(uint8_t reg_address) const
    {
        const uint8_t mem_page = (reg_address > 0x7Fu) ? (uint8_t)MEM_PAGE_HIGH_ADDR
                                                       : (uint8_t)MEM_PAGE_LOW_ADDR;
        if (mem_page == _mem_page)
        {
            return;
        }

        uint8_t st[2] = {};
        _spi_read_raw(REG_MEM_PAGE, st, sizeof(st));
        const uint8_t reg = (uint8_t)((st[1] & ~MEM_PAGE_MSK) | mem_page);
        _spi_write_raw(REG_MEM_PAGE, reg);
        _mem_page = mem_page;
    }

    void _spi_write(uint8_t reg_address, uint8_t reg_value) const
    {
        _sync_mem_page(reg_address);
        _spi_write_raw(reg_address, reg_value);
    }

    void _spi_read(uint8_t reg_address, uint8_t *p_buf, unsigned int count) const
    {
        _sync_mem_page(reg_address);
        _spi_read_raw(reg_address, p_buf, count);
    }

    void _spi_write_raw(uint8_t reg_address, uint8_t reg_value) const
    {
        uint8_t p_cmd[2];
        p_cmd[0] = (uint8_t)(SPI_WRITE_CMD | (reg_address & 0x7Fu));
        p_cmd[1] = reg_value;
        SELECT();
        SPI.write(p_cmd, sizeof(p_cmd));
        DESELECT();
    }

    void _spi_read_raw(uint8_t reg_address, uint8_t *p_buf, unsigned int count) const
    {
        p_buf[0] = (uint8_t)(SPI_READ_CMD | (reg_address & 0x7Fu));
        SELECT();
        SPI.exchange(p_buf, p_buf, count);
        DESELECT();
    }

    static uint16_t _u16_le(uint8_t lsb, uint8_t msb)
    {
        return (uint16_t)(((uint16_t)msb << 8) | (uint16_t)lsb);
    }

    static int16_t _i16_le(uint8_t lsb, uint8_t msb)
    {
        return (int16_t)_u16_le(lsb, msb);
    }

    void _read_calib_data(bool pressure)
    {
        uint8_t coeff1[1 + 23] = {};
        uint8_t coeff2[1 + 14] = {};
        _spi_read(REG_COEFF1, coeff1, sizeof(coeff1));
        _spi_read(REG_COEFF2, coeff2, sizeof(coeff2));

        uint8_t c[37] = {};
        for (unsigned i = 0; i < 23u; ++i)
        {
            c[i] = coeff1[1u + i];
        }
        for (unsigned i = 0; i < 14u; ++i)
        {
            c[23u + i] = coeff2[1u + i];
        }

        _par_t1 = _u16_le(c[31], c[32]);
        _par_t2 = _i16_le(c[0], c[1]);
        _par_t3 = (int8_t)c[2];

        _par_h1 = (uint16_t)(((uint16_t)c[25] << 4) | (c[24] & 0x0Fu));
        _par_h2 = (uint16_t)(((uint16_t)c[23] << 4) | (c[24] >> 4));
        _par_h3 = (int8_t)c[26];
        _par_h4 = (int8_t)c[27];
        _par_h5 = (int8_t)c[28];
        _par_h6 = c[29];
        _par_h7 = (int8_t)c[30];

        if (!pressure)
        {
            return;
        }

        _par_p1 = _u16_le(c[4], c[5]);
        _par_p2 = _i16_le(c[6], c[7]);
        _par_p3 = (int8_t)c[8];
        _par_p4 = _i16_le(c[10], c[11]);
        _par_p5 = _i16_le(c[12], c[13]);
        _par_p6 = (int8_t)c[15];
        _par_p7 = (int8_t)c[14];
        _par_p8 = _i16_le(c[18], c[19]);
        _par_p9 = _i16_le(c[20], c[21]);
        _par_p10 = c[22];
    }
};

#endif
