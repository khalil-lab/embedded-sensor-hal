#include "sensor_bus.h"

/* This translation unit exists so the library always has at least one object
 * even on platforms that only use the inline helpers; it also anchors a place
 * for shared bus utilities (e.g. register-masked writes) as the HAL grows. */

sensor_status_t sensor_bus_write_u8(sensor_bus_t *bus, uint8_t dev_addr, uint8_t reg, uint8_t value)
{
    return sensor_bus_write(bus, dev_addr, reg, &value, 1);
}
