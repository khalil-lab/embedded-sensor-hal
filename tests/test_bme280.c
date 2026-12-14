#include "bme280.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    uint8_t regs[256];
    uint8_t last_write_reg;
    uint8_t last_write_val;
    size_t write_count;
    size_t read_count;
} fake_bus_ctx_t;

static sensor_status_t fake_write(sensor_bus_t *bus, uint8_t dev_addr, uint8_t reg,
                                  const uint8_t *buf, size_t len)
{
    (void)dev_addr;
    fake_bus_ctx_t *ctx = (fake_bus_ctx_t *)bus->ctx;
    if (!buf && len > 0) return SENSOR_ERR_INVALID_ARG;
    for (size_t i = 0; i < len; i++) {
        ctx->regs[(uint8_t)(reg + i)] = buf[i];
    }
    ctx->last_write_reg = reg;
    ctx->last_write_val = len ? buf[0] : 0;
    ctx->write_count++;
    return SENSOR_OK;
}

static sensor_status_t fake_read(sensor_bus_t *bus, uint8_t dev_addr, uint8_t reg,
                                 uint8_t *buf, size_t len)
{
    (void)dev_addr;
    fake_bus_ctx_t *ctx = (fake_bus_ctx_t *)bus->ctx;
    for (size_t i = 0; i < len; i++) {
        buf[i] = ctx->regs[(uint8_t)(reg + i)];
    }
    ctx->read_count++;
    return SENSOR_OK;
}

static sensor_status_t fake_delay(sensor_bus_t *bus, uint32_t ms)
{
    (void)bus;
    (void)ms;
    return SENSOR_OK;
}

static void load_default_calibration(fake_bus_ctx_t *ctx)
{
    /* Calibration values taken from the Bosch datasheet example. */
    /* 0x88..0xA1 */
    uint8_t c1[26] = {0};
    /* dig_T1 = 27504 */
    c1[0] = 27504 & 0xFF; c1[1] = (27504 >> 8) & 0xFF;
    /* dig_T2 = 26435 */
    c1[2] = (uint8_t)(26435 & 0xFF); c1[3] = (uint8_t)((26435 >> 8) & 0xFF);
    /* dig_T3 = -1000 */
    c1[4] = (uint8_t)((int16_t)-1000 & 0xFF); c1[5] = (uint8_t)(((int16_t)-1000 >> 8) & 0xFF);
    /* dig_P1 = 36477 */
    c1[6] = (uint8_t)(36477 & 0xFF); c1[7] = (uint8_t)((36477 >> 8) & 0xFF);
    /* dig_P2 = -10685 */
    c1[8] = (uint8_t)((int16_t)-10685 & 0xFF); c1[9] = (uint8_t)(((int16_t)-10685 >> 8) & 0xFF);
    /* dig_P3 = 3024 */ c1[10] = (uint8_t)(3024 & 0xFF); c1[11] = (uint8_t)((3024 >> 8) & 0xFF);
    /* dig_P4 = 2855 */ c1[12] = (uint8_t)(2855 & 0xFF); c1[13] = (uint8_t)((2855 >> 8) & 0xFF);
    /* dig_P5 = 140 */  c1[14] = (uint8_t)(140 & 0xFF);  c1[15] = (uint8_t)((140 >> 8) & 0xFF);
    /* dig_P6 = -7 */   c1[16] = (uint8_t)((int16_t)-7 & 0xFF); c1[17] = 0xFF;
    /* dig_P7 = 15500 */c1[18] = (uint8_t)(15500 & 0xFF); c1[19] = (uint8_t)((15500 >> 8) & 0xFF);
    /* dig_P8 = -14600 */ { int16_t v = -14600; c1[20] = (uint8_t)(v & 0xFF); c1[21] = (uint8_t)((v >> 8) & 0xFF); }
    /* dig_P9 = 6000 */ c1[22] = (uint8_t)(6000 & 0xFF); c1[23] = (uint8_t)((6000 >> 8) & 0xFF);
    /* dig_H1 at 0xA1 */ c1[25] = 75;

    memcpy(&ctx->regs[0x88], c1, sizeof(c1));

    /* 0xE1..0xE7 */
    ctx->regs[0xE1] = 0x00; /* H2 low */
    ctx->regs[0xE2] = 0x01; /* H2 high -> 256 */
    ctx->regs[0xE3] = 0;    /* H3 */
    ctx->regs[0xE4] = 0x00; /* H4/H5 packed */
    ctx->regs[0xE5] = 0x00;
    ctx->regs[0xE6] = 0x00;
    ctx->regs[0xE7] = 30;   /* H6 */
}

static void load_bosch_example(fake_bus_ctx_t *ctx)
{
    load_default_calibration(ctx);
    /* Datasheet example raw ADC values: temp=519888, press=415148, hum=30500 */
    /* Registers 0xF7..0xFE: press msb, lsb, xlsb, temp msb,lsb,xlsb, hum msb,lsb */
    int32_t adc_t = 519888;
    int32_t adc_p = 415148;
    int32_t adc_h = 30500;
    ctx->regs[0xF7] = (uint8_t)((adc_p >> 12) & 0xFF);
    ctx->regs[0xF8] = (uint8_t)((adc_p >> 4) & 0xFF);
    ctx->regs[0xF9] = (uint8_t)((adc_p & 0xF) << 4);
    ctx->regs[0xFA] = (uint8_t)((adc_t >> 12) & 0xFF);
    ctx->regs[0xFB] = (uint8_t)((adc_t >> 4) & 0xFF);
    ctx->regs[0xFC] = (uint8_t)((adc_t & 0xF) << 4);
    ctx->regs[0xFD] = (uint8_t)((adc_h >> 8) & 0xFF);
    ctx->regs[0xFE] = (uint8_t)(adc_h & 0xFF);
}

#define CHECK(name, cond) do { \
    if (!(cond)) { \
        printf("FAIL: %s\n", name); \
        failures++; \
    } else { \
        printf("ok: %s\n", name); \
    } \
} while (0)

int run_bme280_tests(void)
{
    int failures = 0;
    fake_bus_ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));
    /* Chip id and status */
    ctx.regs[0xD0] = 0x60;
    ctx.regs[0xF3] = 0x00; /* im_update clear */
    load_bosch_example(&ctx);

    sensor_bus_t bus = {0};
    bus.write = fake_write;
    bus.read = fake_read;
    bus.delay_ms = fake_delay;
    bus.ctx = &ctx;

    bme280_t dev;
    sensor_status_t st = bme280_init(&dev, &bus, BME280_I2C_ADDR_PRIMARY);
    CHECK("init returns ok", st == SENSOR_OK);
    CHECK("init sets initialized", dev.initialized == true);
    CHECK("calib dig_T1", dev.calib.dig_t1 == 27504);
    CHECK("calib dig_T2", dev.calib.dig_t2 == 26435);
    CHECK("calib dig_T3", dev.calib.dig_t3 == -1000);

    bme280_config_t cfg = {
        .osrs_t = BME280_OSRS_X2,
        .osrs_p = BME280_OSRS_X16,
        .osrs_h = BME280_OSRS_X1,
        .filter = BME280_FILTER_16,
        .mode = BME280_MODE_NORMAL
    };
    st = bme280_configure(&dev, &cfg);
    CHECK("configure returns ok", st == SENSOR_OK);
    CHECK("ctrl_hum written", ctx.regs[0xF2] == 0x01);
    CHECK("config written (filter)", ctx.regs[0xF5] == (BME280_FILTER_16 << 2));
    CHECK("ctrl_meas written", ctx.regs[0xF4] == (uint8_t)((BME280_OSRS_X2 << 5) | (BME280_OSRS_X16 << 2) | BME280_MODE_NORMAL));

    bme280_sample_t sample = {0};
    st = bme280_read_sample(&dev, &sample);
    CHECK("read_sample returns ok", st == SENSOR_OK);
    /* Bosch datasheet example: 25.08 C, 100653.27 Pa, 45.708 %RH (approx with integer math) */
    CHECK("temperature ~25.08C", sample.temperature_centi_c >= 2507 && sample.temperature_centi_c <= 2509);
    CHECK("pressure ~100653Pa", sample.pressure_pa > 100500 && sample.pressure_pa < 100800);
    CHECK("humidity is non-zero", sample.humidity_milli_pct > 0 && sample.humidity_milli_pct <= 100000);

    /* Invalid args */
    CHECK("init null dev", bme280_init(NULL, &bus, 0x76) == SENSOR_ERR_INVALID_ARG);
    CHECK("read null out", bme280_read_sample(&dev, NULL) == SENSOR_ERR_INVALID_ARG);

    /* Bad chip id */
    fake_bus_ctx_t bad = ctx;
    bad.regs[0xD0] = 0x00;
    sensor_bus_t bad_bus = bus;
    bad_bus.ctx = &bad;
    bme280_t dev2;
    st = bme280_init(&dev2, &bad_bus, 0x76);
    CHECK("wrong chip id rejected", st == SENSOR_ERR_NOT_READY);

    return failures;
}
