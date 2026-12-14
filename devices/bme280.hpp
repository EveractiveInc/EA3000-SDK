#ifndef __bme280_hpp_included__
#define __bme280_hpp_included__

#ifndef BME280_CHECK_CHIP_ID
#define BME280_CHECK_CHIP_ID false
#endif

#include <stdint.h>
#include "temp_humidity_press.hpp"

template
<
    const auto& SPI,
    void SELECT(void),
    void DESELECT(void)
>
struct bme280 : temp_humidity_press_i
{
    static constexpr uint32_t BME280_RESET_MS = 3;
    static constexpr uint32_t BME280_INIT_MS = 10;
    /***
     *
     *  Mode:
     *   Sleep mode: idle, lowest active power mode
     *   Forced mode: used to perform one measurement
     *   Normal mode: used to perform repeated periodic measurements
     *
     ***/
    enum mode_e
    {
        MODE_SLEEP    = 0b00,
        MODE_FORCED   = 0b01,
        MODE_FORCED_1 = 0b10,
        MODE_NORMAL   = 0b11,
    };

    /* Register addresses */
    enum REGISTER_ADDR
    {
        REG_DIG_T1_LSB = 0x88,
        REG_DIG_T1_MSB = 0x89,
        REG_DIG_T2_LSB = 0x8A,
        REG_DIG_T2_MSB = 0x8B,
        REG_DIG_T3_LSB = 0x8C,
        REG_DIG_T3_MSB = 0x8D,
        REG_DIG_P1_LSB = 0x8E,
        REG_DIG_P1_MSB = 0x8F,
        REG_DIG_P2_LSB = 0x90,
        REG_DIG_P2_MSB = 0x91,
        REG_DIG_P3_LSB = 0x92,
        REG_DIG_P3_MSB = 0x93,
        REG_DIG_P4_LSB = 0x94,
        REG_DIG_P4_MSB = 0x95,
        REG_DIG_P5_LSB = 0x96,
        REG_DIG_P5_MSB = 0x97,
        REG_DIG_P6_LSB = 0x98,
        REG_DIG_P6_MSB = 0x99,
        REG_DIG_P7_LSB = 0x9A,
        REG_DIG_P7_MSB = 0x9B,
        REG_DIG_P8_LSB = 0x9C,
        REG_DIG_P8_MSB = 0x9D,
        REG_DIG_P9_LSB = 0x9E,
        REG_DIG_P9_MSB = 0x9F,
        REG_DIG_H1     = 0xA1,
        REG_DIG_H2_LSB = 0xE1,
        REG_DIG_H2_MSB = 0xE2,
        REG_DIG_H3     = 0xE3,
        REG_DIG_H4_MSB = 0xE4,
        REG_DIG_H4_H5_LSB = 0xE5,
        REG_DIG_H5_MSB = 0xE6,
        REG_DIG_H6 = 0xE7,
        REG_ID = 0xD0,
        REG_RESET = 0xE0,
        REG_CTRL_HUM = 0xF2,
        REG_STATUS = 0xF3,
        REG_CTRL_MEAS = 0xF4,
        REG_CONFIG = 0xF5,
        REG_PRESS_MSB = 0xF7,
        REG_PRESS_LSB = 0xF8,
        REG_PRESS_XLSB = 0xF9,
        REG_TEMP_MSB = 0xFA,
        REG_TEMP_LSB = 0xFB,
        REG_TEMP_XLSB = 0xFC,
        REG_HUM_MSB = 0xFD,
        REG_HUM_LSB = 0xFE,
    };

    enum SPI_CMD
    {
        SPI_WRITE_CMD = (0b0 << 7),
        SPI_READ_CMD  = (0b1 << 7),
    };

    enum MISC_REG_VALS
    {
        SW_RESET_VAL = 0xB6,

        CTRL_OSRS_SKIP = 0x00,
        CTRL_OSRS_OVSMP_X1 = 0x01,
        CTRL_OSRS_OVSMP_X2 = 0x02,
        CTRL_OSRS_OVSMP_X4 = 0x03,
        CTRL_OSRS_OVSMP_X8 = 0x04,
        CTRL_OSRS_OVSMP_X16 = 0x05,

        BME280_CHIP_ID = 0x60,

    };

    enum ERROR_CODES
    {
        STATUS_NOERR = 0x0,
        STATUS_CHIPID_MISMATCH = 0x1,
    };

    /* Soft reset the sensor */
    void reset(void)
    {
        /* Write soft reset value */
        _spi_write(REG_RESET, SW_RESET_VAL);

    }

    /* Sensor initialization and configuration after reset
     *
     * From the datasheet the time to first communication is 2 ms */
    void init(bool pressure = false)
    {
        /****
         It takes ~2 ms for the sensor to copy NVM data to data registers.
           A busy wait here checking bit 0 of REG_STATUS can indicate when copying is done.
           Instead a 3ms sleep is added between reset() and init() in main.
           This is a 50% margin to cover temperature and process variation.
         ****/
#if (BME280_CHECK_CHIP_ID)
        /* for board bringup only */
        {
            uint8_t p_in[2]; //1 cmd byte + 1 read bytes
            uint32_t status = 0;

            _spi_read(REG_ID, p_in, sizeof(p_in));

            if (p_in[1] != BME280_CHIP_ID)
            {
                /* error */
                status |= STATUS_CHIPID_MISMATCH;
            }
        }
#endif

        /***
         *
         * Read calibration data:
         *   Dig_T1 - Dig_T3
         *   Dig_H1 - Dig_H6
         *
         ***/
        _read_calib_data(pressure);

        _configure(MODE_FORCED, pressure);
    }

    /* Trigger one forced-mode conversion (calibration must already be loaded). */
    void measure(bool pressure = false)
    {
        _configure(MODE_FORCED, pressure);
    }

    /* A blocking call that begins a read operation and then blocks until it completes.
     * The values for temperature is in 12.4 fixed-point format.
     * The value for humidity is in 8.8 fixed-point format. */
    void read(uint16_t * const temperature, uint16_t * const humidity, uint16_t * const pressure)
    {
        uint16_t humidity_adc;
        uint32_t temp_adc;
        uint32_t press_adc;
        uint8_t p_in_T[4] = {}; //1 cmd byte + 3 read bytes
        uint8_t p_in_H[3] = {}; //1 cmd byte + 2 read bytes
        uint8_t p_in_P[4] = {}; //1 cmd byte + 3 read bytes

        /****
         It takes ~5.5 ms for the sensor to complete temperature and humidity
           measurements. This wait+margin is added between init() and read() in main.
           There is no alternative in forced mode. Bit 3 of REG_STATUS doesn't seem
           to be set in forced mode which could have be an indicator that measurements
           are done.
         ****/

        if (nullptr != temperature)
        {
            /***
             *
             * Temperature
             *
             * temp_adc[19:12] = TEMP_MSB[7:0]
             * temp_adc[11:4]  = TEMP_LSB[7:0]
             * temp_adc[3:0]   = TEMP_XLSB[7:4]
             *
             ***/
            _spi_read(REG_TEMP_MSB, p_in_T, sizeof(p_in_T));
            temp_adc = (((uint32_t)p_in_T[1] << 12) | ((uint32_t)p_in_T[2] << 4) | (((uint32_t)p_in_T[3] & 0x000000F0) >> 4));
            *temperature = _val_to_temperature((int32_t)temp_adc);
        }

        if (nullptr != humidity)
        {
            /***
             *
             * Relative Humidity
             *
             * humidity_adc[15:8] = HUM_MSB[7:0]
             * humidity_adc[7:0]  = HUM_LSB[7:0]
             *
             ***/
            _spi_read(REG_HUM_MSB, p_in_H, (sizeof(p_in_H)));
            humidity_adc = (uint16_t)(((uint16_t)p_in_H[1] << 8) | (uint16_t)p_in_H[2]);
            *humidity = _val_to_humidity((int32_t)humidity_adc);
        }

        if (nullptr != pressure)
        {
            /***
             *
             * Pressure
             *
             * press_adc[19:12] = PRESS_MSB[7:0]
             * press_adc[11:4]  = PRESS_LSB[7:0]
             * press_adc[3:0]   = PRESS_XLSB[7:4]
             *
             ***/
            _spi_read(REG_PRESS_MSB, p_in_P, sizeof(p_in_P));
            press_adc = (((uint32_t)p_in_P[1] << 12) | ((uint32_t)p_in_P[2] << 4) | (((uint32_t)p_in_P[3] & 0x000000F0) >> 4));
            *pressure = _val_to_pressure(press_adc);
        }
    }

    bool isAttached(void)
    {
        /* Initialize to supress warning. This may be related to the underlying
         * spi object using this pointer unitialized in the link time optimizer's eyes.
         * 1 cmd byte + 1 read bytes
         */
        uint8_t p_in[2] = {};

        _spi_read(REG_ID, p_in, sizeof(p_in));

        return (p_in[1] == BME280_CHIP_ID);
    }

private:
    int32_t _dig_T1;
    int32_t _dig_T2;
    int32_t _dig_T3;
    int32_t _dig_H1;
    int32_t _dig_H2;
    int32_t _dig_H3;
    int32_t _dig_H4;
    int32_t _dig_H5;
    int32_t _dig_H6;
    uint16_t _dig_P1;
    int16_t _dig_P2;
    int16_t _dig_P3;
    int16_t _dig_P4;
    int16_t _dig_P5;
    int16_t _dig_P6;
    int16_t _dig_P7;
    int16_t _dig_P8;
    int16_t _dig_P9;
    int32_t _t_fine;

    /* Change the sensor operating parameters */
    void _configure(mode_e mode, bool pressure) const
    {
        uint8_t val;

        /****
         Note:
           The order of register writes is important.
           1. The setting of mode bits CANNOT be combined with setting
           sampling rate for temperature. This measns there have to be two
           writes to REG_CTRL_MEAS.

           2. REG_CTRL_HUM must be written prior to REG_CTRL_MEAS
           ****/

        /* Write ctrl_hum */
        /* Humidity sampling set to x1 */
        _spi_write(REG_CTRL_HUM, CTRL_OSRS_OVSMP_X1);

        /* Write ctrk_meas */
        /* Temperature sampling set to x1, Pressure sampling off */
        val = (CTRL_OSRS_OVSMP_X1 << 5);

        /* Enable pressure sensing as well if parameter is set */
        if (pressure)
        {
            val |= (CTRL_OSRS_OVSMP_X1 << 2);
        }

        _spi_write(REG_CTRL_MEAS, val);

        /* Write config=0b0 */
        /* Filter off */
        _spi_write(REG_CONFIG, 0x0);

        /* Write mode bit to start measurement */
        _spi_write(REG_CTRL_MEAS, (val | mode));
    }

    /* temperature conversion for this part */
    int16_t _val_to_temperature(int32_t val)
    {
        int32_t var1, var2, temp;
        int16_t temp_q12pt4;

        var1 = ((((((val>>3) - ((int32_t)_dig_T1<<1))) * (int32_t)_dig_T2)) >> 11);
        /* ((adc/8 - T1*2) * (T2))/2^11 */
        var2 = ((((((val>>4) - ((int32_t)_dig_T1)) * ((val>>4) - ((int32_t)_dig_T1))) >> 12) * ((int32_t)_dig_T3)) >> 14);
        /* (((val/16 - T1) * (val/16 - T1))/2^12 * T3)/2^14 */
        _t_fine = var1 + var2;

        /***
         *
         * Convert to 16 bits and to kelvin
         * Input resolution is 0.01 deg C
         * T(K) = T(C)*0.01 + 273.15
         * Input format is Q12.4: T(k) in Q12.4 = (T(C)*0.01 + 273.15)x2^4
         * 273.15x2^4 -> 4370;
         *
         * temp = (_t_fine * 5 + 128) >> 8;
         * temp = (temp * 16 / 100) + 4370;
         *
         * Range = -40(=233.15 in Q12.4 = 0x0E92) to 85(=358.15 in Q12.4 = 0x1662)
         *
         ***/

        temp = (((((_t_fine * 5)>>7) + 1 )* 8 / 100) + 4370);
        temp_q12pt4 = (int16_t)(temp < 0x0E92 ? 0x0E92: temp);
        temp_q12pt4  = (temp_q12pt4 > 0x1662 ? 0x1662 : temp_q12pt4);

        return temp_q12pt4;
    }

    uint16_t _val_to_humidity(int32_t val) const
    {
        int32_t v_x1_u32r;

        v_x1_u32r = (_t_fine - ((int32_t)76800));
        v_x1_u32r = (((((val<<14) - (((int32_t)_dig_H4)<<20) - (((int32_t)_dig_H5)*v_x1_u32r)) + ((int32_t)16384))>>15) * \
            (((((((v_x1_u32r * ((int32_t)_dig_H6))>>10) * (((v_x1_u32r * ((int32_t)_dig_H3))>>11) + \
            ((int32_t)32768)))>>10) + ((int32_t)2097152)) * ((int32_t)_dig_H2) + 8192)>>14));
        v_x1_u32r = (v_x1_u32r - (((((v_x1_u32r >> 15) * (v_x1_u32r >> 15)) >> 7) * ((int32_t)_dig_H1)) >> 4));

        /****
         *
         * Q22.10 format: 32 bits total, 10 for fractional part, 22 integer bits
         * 419430400 = 0x1900 0000; 419430400 >> 12 = 0x19000 = 102400
         * 102400 in Q22.10 = 100 in decimal
         *
         ****/
        v_x1_u32r = (v_x1_u32r < 0 ? 0: v_x1_u32r);
        v_x1_u32r = (v_x1_u32r > 419430400 ? 419430400 : v_x1_u32r);

        /***
         *
         * Convert to 8.8 fixed point format
         * >>14: 12 bit shift for Q22.10 and 2 more for Q8.8
         * Range: 0 - 100% RH = (0 - x6400 in Q8.8)
         *
         ***/
        v_x1_u32r = (v_x1_u32r>>14);
        return (uint16_t) v_x1_u32r;
    }

    /* Based on https://github.com/BoschSensortec/BME280_driver/blob/master/bme280.c */
    uint16_t _val_to_pressure(uint32_t val)
    {
        int64_t var1;
        int64_t var2;
        int64_t var3;
        int64_t var4;
        uint32_t pressure;
        uint32_t pressure_min = 3000000;
        uint32_t pressure_max = 11000000;

        var1 = ((int64_t)_t_fine) - 128000;
        var2 = var1 * var1 * (int64_t)_dig_P6;
        var2 = var2 + ((var1 * (int64_t)_dig_P5) * 131072);
        var2 = var2 + (((int64_t)_dig_P4) * 34359738368);
        var1 = ((var1 * var1 * (int64_t)_dig_P3) / 256) + ((var1 * ((int64_t)_dig_P2) * 4096));
        var3 = ((int64_t)1) * 140737488355328;
        var1 = (var3 + var1) * ((int64_t)_dig_P1) / 8589934592;

        /* To avoid divide by zero exception */
        if (var1 != 0)
        {
            var4 = 1048576 - val;
            var4 = (((var4 * (int64_t)(2147483648)) - var2) * 3125) / var1;
            var1 = (((int64_t)_dig_P9) * (var4 / 8192) * (var4 / 8192)) / 33554432;
            var2 = (((int64_t)_dig_P8) * var4) / 524288;
            var4 = ((var4 + var1 + var2) / 256) + (((int64_t)_dig_P7) * 16);
            pressure = (uint32_t)(((var4 / 2) * 100) / 128);

            if (pressure < pressure_min)
            {
                pressure = pressure_min;
            }
            else if (pressure > pressure_max)
            {
                pressure = pressure_max;
            }
        }
        else
        {
            pressure = pressure_min;
        }

        /* Convert to hPa */
        return (int16_t)((pressure / 10000));
    }

    void _spi_write(uint8_t const reg_address, uint8_t const reg_value) const
    {
        uint8_t p_cmd[2];

        p_cmd[0] = (SPI_WRITE_CMD | ((uint8_t)(reg_address) & 0x7F));
        p_cmd[1] = reg_value;

        SELECT();
        SPI.write(p_cmd, sizeof(p_cmd));
        DESELECT();
    }

    void _spi_read(uint8_t const reg_address, uint8_t *p_buf, unsigned int const count) const
    {
        p_buf[0] = (SPI_READ_CMD | reg_address);

        SELECT();
        SPI.exchange(p_buf, p_buf, count);
        DESELECT();
    }

    void _read_calib_data(bool pressure)
    {
        /***
         *
         * Read:
         * Dig_T1 - Dig_T3
         * Dig_H1 - Dig_H6
         *
         ***/
        uint8_t p_in_T[7] = {}; //1 cmd byte + 6 read bytes
        uint8_t p_in_H1[2] = {}; //1 cmd byte + 1 read bytes
        uint8_t p_in_H[8] = {}; //1 cmd byte + 7 read bytes
        uint8_t p_in_P[19] = {}; //1 cmd byte + 18 read bytes

        _spi_read(REG_DIG_T1_LSB, p_in_T, sizeof(p_in_T));

        _spi_read(REG_DIG_H1, p_in_H1, sizeof(p_in_H1));

        _spi_read(REG_DIG_H2_LSB, p_in_H, sizeof(p_in_H));

        /***
         *
         * Consecutive addresses: REG_DIG_T1_LSB = 0x88, REG_DIG_T3_MSB = 0x8D
         *
         * dig_T1[15:8] = DIG_T1_MSB  dig_T1[7:0] = DIG_T1_LSB
         * dig_T2[15:8] = DIG_T2_MSB  dig_T2[7:0] = DIG_T2_LSB
         * dig_T3[15:8] = DIG_T3_MSB  dig_T3[7:0] = DIG_T3_LSB
         *
         ***/
        _dig_T1 = (((int32_t)p_in_T[2] << 8) | (int32_t)p_in_T[1]);
        _dig_T2 = (((int32_t)p_in_T[4] << 8) | (int32_t)p_in_T[3]);
        _dig_T3 = (((int32_t)p_in_T[6] << 8) | (int32_t)p_in_T[5]);

        if (pressure)
        {
            _spi_read(REG_DIG_P1_LSB, p_in_P, sizeof(p_in_P));

            _dig_P1 = (uint16_t)((uint16_t)p_in_P[2] << 8  | (uint16_t)p_in_P[1]);
            _dig_P2 = (int16_t)((int16_t)p_in_P[4] << 8  | (int16_t)p_in_P[3]);
            _dig_P3 = (int16_t)((int16_t)p_in_P[6] << 8  | (int16_t)p_in_P[5]);
            _dig_P4 = (int16_t)((int16_t)p_in_P[8] << 8  | (int16_t)p_in_P[7]);
            _dig_P5 = (int16_t)((int16_t)p_in_P[10] << 8 | (int16_t)p_in_P[9]);
            _dig_P6 = (int16_t)((int16_t)p_in_P[12] << 8 | (int16_t)p_in_P[11]);
            _dig_P7 = (int16_t)((int16_t)p_in_P[14] << 8 | (int16_t)p_in_P[13]);
            _dig_P8 = (int16_t)((int16_t)p_in_P[16] << 8 | (int16_t)p_in_P[15]);
            _dig_P9 = (int16_t)((int16_t)p_in_P[18] << 8 | (int16_t)p_in_P[17]);
        }

        /***
         *
         * REG_DIG_H1 = 0xA1
         * Consecutive addresses: REG_DIG_H2_LSB = 0xE1, REG_DIG_H6 = 0xE7
         *
         * dig_H1[7:0] = DIG_H1
         * dig_H2[15:8] = DIG_H2_MSB  dig_H2[7:0] = DIG_H2_LSB
         * dig_H3[7:0] = DIG_H3
         * dig_H4[11:4] = DIG_H4_MSB  dig_H4[3:0] = DIG_H4_H5_LSB[3:0]
         * dig_H5[11:4] = DIG_H5_MSB  dig_H5[3:0] = DIG_H4_H5_LSB[7:4]
         * dig_H6[7:0] = DIG_H6
         *
         ***/
        _dig_H1 = (int32_t)p_in_H1[1];
        _dig_H2 = (((int32_t)p_in_H[2] << 8) | (int32_t)p_in_H[1]);
        _dig_H3 = (int32_t)p_in_H[3];
        _dig_H4 = (((int32_t)p_in_H[4] << 4) | ((int32_t)p_in_H[5] & 0x000F));
        _dig_H5 = (((int32_t)p_in_H[6] << 4) | (((int32_t)p_in_H[5] & 0x00F0) >> 4));
        _dig_H6 = (int32_t)p_in_H[7];

    }
};

#endif
