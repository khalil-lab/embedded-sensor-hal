#include "bme280.h"

#include <string.h>

#define BME280_REG_ID        0xD0
#define BME280_REG_RESET     0xE0
#define BME280_REG_CTRL_HUM  0xF2
#define BME280_REG_STATUS    0xF3
#define BME280_REG_CTRL_MEAS 0xF4
#define BME280_REG_CONFIG    0xF5
#define BME280_REG_PRESS_MSB 0xF7
#define BME280_REG_CALIB00   0x88
#define BME280_REG_CALIB26   0xE1

#define BME280_RESET_VALUE   0xB6
#define BME280_STATUS_IM_UPDATE 0x01

static sensor_status_t read_u8(bme280_t *dev, uint8_t reg, uint8_t *v)
{
    return sensor_bus_read(dev->bus, dev->addr, reg, v, 1);
}

static sensor_status_t write_u8(bme280_t *dev, uint8_t reg, uint8_t v)
{
    return sensor_bus_write(dev->bus, dev->addr, reg, &v, 1);
}

static uint16_t u16_le(const uint8_t *b) { return (uint16_t)((uint16_t)b[0] | ((uint16_t)b[1] << 8)); }
static int16_t s16_le(const uint8_t *b) { return (int16_t)u16_le(b); }

static sensor_status_t bme280_read_calibration(bme280_t *dev)
{
    uint8_t c1[26];
    uint8_t c2[7];
    sensor_status_t st = sensor_bus_read(dev->bus, dev->addr, BME280_REG_CALIB00, c1, sizeof(c1));
    if (st != SENSOR_OK) return st;
    st = sensor_bus_read(dev->bus, dev->addr, BME280_REG_CALIB26, c2, sizeof(c2));
    if (st != SENSOR_OK) return st;

    dev->calib.dig_t1 = u16_le(&c1[0]);
    dev->calib.dig_t2 = s16_le(&c1[2]);
    dev->calib.dig_t3 = s16_le(&c1[4]);
    dev->calib.dig_p1 = u16_le(&c1[6]);
    dev->calib.dig_p2 = s16_le(&c1[8]);
    dev->calib.dig_p3 = s16_le(&c1[10]);
    dev->calib.dig_p4 = s16_le(&c1[12]);
    dev->calib.dig_p5 = s16_le(&c1[14]);
    dev->calib.dig_p6 = s16_le(&c1[16]);
    dev->calib.dig_p7 = s16_le(&c1[18]);
    dev->calib.dig_p8 = s16_le(&c1[20]);
    dev->calib.dig_p9 = s16_le(&c1[22]);
    dev->calib.dig_h1 = c1[25];
    dev->calib.dig_h2 = s16_le(&c2[0]);
    dev->calib.dig_h3 = c2[2];
    dev->calib.dig_h4 = (int16_t)((((int16_t)c2[3]) << 4) | (c2[4] & 0x0F));
    dev->calib.dig_h5 = (int16_t)((((int16_t)c2[5]) << 4) | ((c2[4] >> 4) & 0x0F));
    dev->calib.dig_h6 = (int8_t)c2[6];
    return SENSOR_OK;
}

sensor_status_t bme280_read_id(bme280_t *dev, uint8_t *id)
{
    if (!dev || !dev->bus || !id) return SENSOR_ERR_INVALID_ARG;
    return read_u8(dev, BME280_REG_ID, id);
}

sensor_status_t bme280_soft_reset(bme280_t *dev)
{
    if (!dev || !dev->bus) return SENSOR_ERR_INVALID_ARG;
    sensor_status_t st = write_u8(dev, BME280_REG_RESET, BME280_RESET_VALUE);
    if (st != SENSOR_OK) return st;
    if (dev->bus->delay_ms) dev->bus->delay_ms(dev->bus, 2);
    return SENSOR_OK;
}

sensor_status_t bme280_init(bme280_t *dev, sensor_bus_t *bus, uint8_t addr)
{
    if (!dev || !bus) return SENSOR_ERR_INVALID_ARG;
    memset(dev, 0, sizeof(*dev));
    dev->bus = bus;
    dev->addr = addr;

    uint8_t id = 0;
    sensor_status_t st = bme280_read_id(dev, &id);
    if (st != SENSOR_OK) return st;
    if (id != BME280_CHIP_ID) return SENSOR_ERR_NOT_READY;

    st = bme280_soft_reset(dev);
    if (st != SENSOR_OK) return st;

    /* Wait for NVM copy to complete (im_update cleared). */
    for (int i = 0; i < 10; i++) {
        uint8_t status = 0;
        st = read_u8(dev, BME280_REG_STATUS, &status);
        if (st != SENSOR_OK) return st;
        if ((status & BME280_STATUS_IM_UPDATE) == 0) break;
        if (dev->bus->delay_ms) dev->bus->delay_ms(dev->bus, 2);
    }

    st = bme280_read_calibration(dev);
    if (st != SENSOR_OK) return st;

    dev->initialized = true;
    return SENSOR_OK;
}

sensor_status_t bme280_configure(bme280_t *dev, const bme280_config_t *cfg)
{
    if (!dev || !cfg || !dev->initialized) return SENSOR_ERR_INVALID_ARG;
    if (cfg->osrs_h > BME280_OSRS_X16 || cfg->osrs_t > BME280_OSRS_X16 ||
        cfg->osrs_p > BME280_OSRS_X16 || cfg->filter > BME280_FILTER_16) {
        return SENSOR_ERR_INVALID_ARG;
    }

    /* Per datasheet: ctrl_hum must be written before ctrl_meas for changes to take effect. */
    sensor_status_t st = write_u8(dev, BME280_REG_CTRL_HUM, (uint8_t)cfg->osrs_h & 0x07);
    if (st != SENSOR_OK) return st;
    st = write_u8(dev, BME280_REG_CONFIG, (uint8_t)((cfg->filter & 0x07) << 2));
    if (st != SENSOR_OK) return st;
    uint8_t ctrl_meas = (uint8_t)(((cfg->osrs_t & 0x07) << 5) | ((cfg->osrs_p & 0x07) << 2) | (cfg->mode & 0x03));
    return write_u8(dev, BME280_REG_CTRL_MEAS, ctrl_meas);
}

/* Compensation formulas from Bosch Sensortec BME280 datasheet (rev 1.9), section 4.2.3.
 * Integer implementation keeps the driver free of floating point for MCU targets. */

int32_t bme280_compensate_temp_centi(bme280_t *dev, int32_t adc_t)
{
    int32_t var1 = ((((adc_t >> 3) - ((int32_t)dev->calib.dig_t1 << 1))) * ((int32_t)dev->calib.dig_t2)) >> 11;
    int32_t var2 = (((((adc_t >> 4) - ((int32_t)dev->calib.dig_t1)) *
                      ((adc_t >> 4) - ((int32_t)dev->calib.dig_t1))) >> 12) *
                    ((int32_t)dev->calib.dig_t3)) >> 14;
    dev->t_fine = var1 + var2;
    return (dev->t_fine * 5 + 128) >> 8;
}

uint32_t bme280_compensate_pressure_pa(bme280_t *dev, int32_t adc_p)
{
    int64_t var1 = ((int64_t)dev->t_fine) - 128000;
    int64_t var2 = var1 * var1 * (int64_t)dev->calib.dig_p6;
    var2 = var2 + ((var1 * (int64_t)dev->calib.dig_p5) << 17);
    var2 = var2 + (((int64_t)dev->calib.dig_p4) << 35);
    var1 = ((var1 * var1 * (int64_t)dev->calib.dig_p3) >> 8) + ((var1 * (int64_t)dev->calib.dig_p2) << 12);
    var1 = (((((int64_t)1) << 47) + var1)) * ((int64_t)dev->calib.dig_p1) >> 33;
    if (var1 == 0) return 0;
    int64_t p = 1048576 - adc_p;
    p = (((p << 31) - var2) * 3125) / var1;
    var1 = (((int64_t)dev->calib.dig_p9) * (p >> 13) * (p >> 13)) >> 25;
    var2 = (((int64_t)dev->calib.dig_p8) * p) >> 19;
    p = ((p + var1 + var2) >> 8) + (((int64_t)dev->calib.dig_p7) << 4);
    /* p is Q24.8 (Pa * 256) */
    return (uint32_t)(p >> 8);
}

uint32_t bme280_compensate_humidity_milli(const bme280_t *dev, int32_t adc_h)
{
    int32_t v_x1 = dev->t_fine - 76800;
    v_x1 = (((((adc_h << 14) - (((int32_t)dev->calib.dig_h4) << 20) -
               (((int32_t)dev->calib.dig_h5) * v_x1)) + 16384) >> 15) *
            (((((((v_x1 * ((int32_t)dev->calib.dig_h6)) >> 10) *
                 (((v_x1 * ((int32_t)dev->calib.dig_h3)) >> 11) + 32768)) >> 10) + 2097152) *
               ((int32_t)dev->calib.dig_h2) + 8192) >> 14));
    v_x1 = v_x1 - (((((v_x1 >> 15) * (v_x1 >> 15)) >> 7) * ((int32_t)dev->calib.dig_h1)) >> 4);
    if (v_x1 < 0) v_x1 = 0;
    if (v_x1 > 419430400) v_x1 = 419430400;
    /* Q22.10 -> milli-%RH: (v_x1 >> 12) gives %RH*1024/1000 approx; use exact milli scaling */
    uint32_t pct_q22 = (uint32_t)(v_x1 >> 12); /* %RH * 1024 */
    return (pct_q22 * 1000u) / 1024u;
}

sensor_status_t bme280_read_sample(bme280_t *dev, bme280_sample_t *out)
{
    if (!dev || !out || !dev->initialized) return SENSOR_ERR_INVALID_ARG;

    uint8_t raw[8];
    sensor_status_t st = sensor_bus_read(dev->bus, dev->addr, BME280_REG_PRESS_MSB, raw, sizeof(raw));
    if (st != SENSOR_OK) return st;

    int32_t adc_p = ((int32_t)raw[0] << 12) | ((int32_t)raw[1] << 4) | ((int32_t)raw[2] >> 4);
    int32_t adc_t = ((int32_t)raw[3] << 12) | ((int32_t)raw[4] << 4) | ((int32_t)raw[5] >> 4);
    int32_t adc_h = ((int32_t)raw[6] << 8) | (int32_t)raw[7];

    out->temperature_centi_c = bme280_compensate_temp_centi(dev, adc_t);
    out->pressure_pa = bme280_compensate_pressure_pa(dev, adc_p);
    out->humidity_milli_pct = bme280_compensate_humidity_milli(dev, adc_h);
    return SENSOR_OK;
}
