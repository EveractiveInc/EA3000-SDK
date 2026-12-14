/*
 * Copyright (c) 2026 Everactive, Inc. All rights reserved.
 */

#ifndef __SENSOR_COMMON_HPP__
#define __SENSOR_COMMON_HPP__

#include <stdint.h>
#include <stdbool.h>

struct SensorConstants
{
    /* WARNING - if timing of LED blinking is changed, OTA udpates must be tested after in a
     * radio environment with spurious wakeups as they may affect timing which is known to
     * corrupt download packets and cause CRC mismatches
     */
    /* Default LED duration in ms */
    static constexpr unsigned int LED_DURATION_MS = 5;

    /* Default LED off period for multiple blinks in ms */
    static constexpr unsigned int LED_OFF_MS = 250;

    /* Count of wake ups to skip when not associated and power is low */
    /* Added to deal with non-associated cases where we wake on every WRX which is once every 2 seconds
     * so a 30 count of skips would make a blink roughly once every 60 seconds */
    static constexpr uint8_t LED_LOW_POWER_SKIP_COUNT = 30;

    /* Apps board initialization time in ms */
    static constexpr unsigned int APPS_INIT_MS = 20;

    /* Generic block size for UART FW updates, crc checks, etc.. */
    static constexpr unsigned int DEFAULT_BLOCK_SIZE = 256;

    /* Size of each persistence block */
    static constexpr unsigned int PERSISTENCE_BLOCK_SIZE = 4 * 1024;


    /* VCAP threshold value to start EV2 association -> 3300 mV*/
    static constexpr unsigned int VCAP_THRESHOLD_ASSOC = 3300;

    /* FW-275 SCAP threshold value to start EV2 association -> 1600 mV */
    static constexpr unsigned int SCAP_THRESHOLD_ASSOC = 1600;

    /* VCAP and SCAP threshold value for normal operation -> 3000 mV */
    static constexpr unsigned int V_THRESHOLD_PROCESS = 3000;

    /* FW-275 VCAP and SCAP threshold value for partial/minimum operation -> 0mV */
    static constexpr unsigned int V_THRESHOLD_MIN = 0;

    /* Default Sensor Timeout
     *  A sensor will report the a measurement within this time.
     */
    static constexpr uint32_t DEFAULT_SENSING_INTERVAL_SECS = 60;

    /* Unsolicted Sensing Factor
     *  A multiplicative factor to increase the unsolicted interval from the sensing interval.
     */
    static constexpr uint32_t UNSOLICTED_SENSING_FACTOR = 2;

    /* Default Unsolicited Interval
     *  A sensor will sample at this interval if it does not receive a downlink broadcast from
     *  the gateway.
     */
    static constexpr uint32_t DEFAULT_UNSOLICITED_INTERVAL_SECS = DEFAULT_SENSING_INTERVAL_SECS * UNSOLICTED_SENSING_FACTOR;

    /* Maximum Sensing Interval
     *  Used for boundary checking the configurable sensing interval via downlink message
     */
    static constexpr uint32_t MAX_SENSING_INTERVAL_SECS = 10 * 60;

    /* Minimum Sensing Interval
     *  Used for boundary checking the configurable sensing interval via downlink message
     */
    static constexpr uint32_t MIN_SENSING_INTERVAL_SECS = 10;

    /* Minimum SENSOR downlink TLV payload size */
    static constexpr uint32_t MIN_SENSOR_DOWNLINK_PAYLOAD_SIZE = 4;

    /* Connectivity timeout
     *  If we have not heard from the gateway in a while, then re-do the scan for gateways
     *  This is also used for resetting the software watchdog and if it is lengthened, the
     *  WDOG_PERIPHERAL_RUNNING_TIMEOUT constant also needs to be updated
     */
    static constexpr uint32_t CONNECTION_TIMEOUT_SECS = 30 * 60;

    /* Association timeout
     *  If we have not heard from the gateway while waiting for an association response, then
     *  re-do the scan for gateways.  This is also used for resetting the software watchdog and
     *  if it is lengthened, the WDOG_PERIPHERAL_RUNNING_TIMEOUT constant also needs to be updated
     */
    static constexpr uint32_t ASSOCIATION_TIMEOUT_SECS = 5 * 60;

    /* File OTA timeout
     *  If we have not heard OTA traffic from the gateway while waiting for a file transfer, then
     *  exit the file transfer operation and return to normal.
     */
    static constexpr uint32_t OTA_TIMEOUT_SECS = 3 * 60;

    static constexpr unsigned int MAX_RESPONSE_LEN = 64 * 1024;
    static constexpr unsigned int MAX_COMMAND_LEN = 1024;

    /* maximum number of packets to skip before sending by default */
    /* overall time will be this value * this DEFAULT_SENSING_INTERVAL
     * cadence set by the gateway */
    static constexpr uint8_t MAX_SKIPPED_SENSOR_REPORTS = 9;

};

/* Data structure for transferring large blocks of data from a file */
typedef struct transfer_s
{
    uint8_t handle;
    uint8_t imageBankIdx;
    uint16_t block_size;
    uint32_t offset;
    uint32_t file_size;
    uint32_t crc;
} transfer_t;

typedef enum
{
    REQUEST_NONE = 1,
    REQUEST_PULL,
    REQUEST_CLOSE,
} file_request_type_t;

typedef enum
{
    BLINK_WAKEUP =               1,
    BLINK_INSUFFICIENT_ENERGY =  2,
    BLINK_NO_WAKEUP =            3,
    BLINK_NOT_ASSOCIATED =       4,
} led_blinks_t;

typedef enum
{
    IDLE,
    INIT,
    SENSING,
    REPORT_SENSOR_DATA,
    DATA_REQUEST,
    FILE_TRANSFER,
    FILE_CLOSE,
} app_operational_state_t;

/* Data structure for holding application specific flags */
typedef struct flags_s
{
    bool wrx_en = true;
    bool uart_en = false;
    bool swd_en = true;
    bool was_downlink_request_recieved = false;
    app_operational_state_t op_state = app_operational_state_t::IDLE;
} flags_t;

typedef enum : uint8_t
{
    APP_MODE_OFF = 0,
    APP_MODE_NORMAL,
    APP_MODE_TEST,
} app_mode_t;

/* Data structure to hold an accelerometer reading in its raw form. */
struct accel_reading_raw_xyz_i16
{
    int16_t readings[3];
    const int numAxes = 3;
    bool isLowPowerReading = false;
    int mg_per_bit;
};

/* Data structure to hold a temp/hunidity/pressure reading in its raw form. */
struct thp_reading_u16
{
    uint16_t temperature;
    uint16_t humidity;
    uint16_t pressure;
};

#endif
