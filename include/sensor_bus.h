#ifndef SENSOR_BUS_H
#define SENSOR_BUS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SENSOR_OK = 0,
    SENSOR_ERR_IO = -1,
    SENSOR_ERR_INVALID_ARG = -2,
    SENSOR_ERR_NOT_READY = -3,
    SENSOR_ERR_RANGE = -4
} sensor_status_t;

typedef struct sensor_bus sensor_bus_t;

/* Platform-neutral bus interface.
 * Implementations provide either I2C or SPI transport; the driver only depends
 * on this contract, which makes it portable across bare-metal, RTOS and Linux. */
struct sensor_bus {
    sensor_status_t (*write)(sensor_bus_t *bus, uint8_t dev_addr, uint8_t reg,
                             const uint8_t *buf, size_t len);
    sensor_status_t (*read)(sensor_bus_t *bus, uint8_t dev_addr, uint8_t reg,
                            uint8_t *buf, size_t len);
    sensor_status_t (*delay_ms)(sensor_bus_t *bus, uint32_t ms);
    void *ctx; /* driver-private context (e.g. I2C handle, SPI fd) */
};

static inline sensor_status_t sensor_bus_write(sensor_bus_t *bus, uint8_t dev_addr,
                                               uint8_t reg, const uint8_t *buf, size_t len)
{
    if (!bus || !bus->write || (!buf && len > 0)) {
        return SENSOR_ERR_INVALID_ARG;
    }
    return bus->write(bus, dev_addr, reg, buf, len);
}

static inline sensor_status_t sensor_bus_read(sensor_bus_t *bus, uint8_t dev_addr,
                                              uint8_t reg, uint8_t *buf, size_t len)
{
    if (!bus || !bus->read || !buf || len == 0) {
        return SENSOR_ERR_INVALID_ARG;
    }
    return bus->read(bus, dev_addr, reg, buf, len);
}

#ifdef __cplusplus
}
#endif

#endif
