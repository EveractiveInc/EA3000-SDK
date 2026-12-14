#ifndef __TEMP_HUMIDITY_H__
#define __TEMP_HUMIDITY_H__

#include <stdint.h>

/* Empty base class for TEMP_HUMIDITY interface implementations */
struct temp_humidity_i
{
    /* Sensor initialization */
    void init(void) const;

    /* Soft reset the sensor */
    void reset(void);

    /* Temperature in Q12.4 fixed-point format and humidity in Q8.8 */
    void read(int16_t * const /*temperature*/, uint16_t * const /*humidity*/) const;
};

#endif
