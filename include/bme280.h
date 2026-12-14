#ifndef BME280_H
#define BME280_H

#include "sensor_bus.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BME280_I2C_ADDR_PRIMARY   0x76
#define BME280_I2C_ADDR_SECONDARY 0x77
#define BME280_CHIP_ID            0x60

typedef enum {
    BME280_OSRS_SKIP = 0,
    BME280_OSRS_X1 = 1,
    BME280_OSRS_X2 = 2,
    BME280_OSRS_X4 = 3,
    BME280_OSRS_X8 = 4,
    BME280_OSRS_X16 = 5
} bme280_oversampling_t;

typedef enum {
    BME280_MODE_SLEEP = 0,
    BME280_MODE_FORCED = 1,
    BME280_MODE_NORMAL = 3
} bme280_mode_t;

typedef enum {
    BME280_FILTER_OFF = 0,
    BME280_FILTER_2 = 1,
    BME280_FILTER_4 = 2,
    BME280_FILTER_8 = 3,
    BME280_FILTER_16 = 4
} bme280_filter_t;

typedef struct {
    uint16_t dig_t1;
    int16_t dig_t2;
    int16_t dig_t3;
    uint16_t dig_p1;
    int16_t dig_p2;
    int16_t dig_p3;
    int16_t dig_p4;
    int16_t dig_p5;
    int16_t dig_p6;
    int16_t dig_p7;
    int16_t dig_p8;
    int16_t dig_p9;
    uint8_t dig_h1;
    int16_t dig_h2;
    uint8_t dig_h3;
    int16_t dig_h4;
    int16_t dig_h5;
    int8_t dig_h6;
} bme280_calib_t;

typedef struct {
    sensor_bus_t *bus;
    uint8_t addr;
    bme280_calib_t calib;
    int32_t t_fine;
    bool initialized;
} bme280_t;

typedef struct {
    bme280_oversampling_t osrs_t;
    bme280_oversampling_t osrs_p;
    bme280_oversampling_t osrs_h;
    bme280_filter_t filter;
    bme280_mode_t mode;
} bme280_config_t;

typedef struct {
    int32_t temperature_centi_c; /* e.g. 2534 = 25.34 C */
    uint32_t pressure_pa;        /* Pa */
    uint32_t humidity_milli_pct; /* e.g. 45230 = 45.230 %RH */
} bme280_sample_t;

sensor_status_t bme280_init(bme280_t *dev, sensor_bus_t *bus, uint8_t addr);
sensor_status_t bme280_configure(bme280_t *dev, const bme280_config_t *cfg);
sensor_status_t bme280_read_sample(bme280_t *dev, bme280_sample_t *out);
sensor_status_t bme280_read_id(bme280_t *dev, uint8_t *id);
sensor_status_t bme280_soft_reset(bme280_t *dev);

/* Exposed for host-side unit tests of the Bosch compensation formulas. */
int32_t bme280_compensate_temp_centi(bme280_t *dev, int32_t adc_t);
uint32_t bme280_compensate_pressure_pa(bme280_t *dev, int32_t adc_p);
uint32_t bme280_compensate_humidity_milli(const bme280_t *dev, int32_t adc_h);

#ifdef __cplusplus
}
#endif

#endif
