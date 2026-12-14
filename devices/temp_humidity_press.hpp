#ifndef __TEMP_HUMIDITY_PRESS_H__
#define __TEMP_HUMIDITY_PRESS_H__

#include <stdint.h>

struct temp_humidity_press_i
{
    /* Sensor initialization */
    void init(void) const;

    /* Soft reset the sensor */
    void reset(void);

    /* Temperature in Q12.4 fixed-point format and humidity in Q8.8 */
    void read(int16_t * const /*temperature*/, uint16_t * const /*humidity*/) const;
};

#endif
