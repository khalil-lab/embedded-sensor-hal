# embedded-sensor-hal

[![CI](https://github.com/khalil-lab/embedded-sensor-hal/actions/workflows/ci.yml/badge.svg)](https://github.com/khalil-lab/embedded-sensor-hal/actions/workflows/ci.yml)

Portable C driver for the Bosch BME280 environmental sensor (temperature,
pressure, humidity), written against a small platform-neutral bus interface.

The driver is meant to be dropped into bare-metal, RTOS (FreeRTOS/Zephyr), or
embedded-Linux projects. It has no dynamic allocation, no floating-point math,
and no dependency on a specific MCU SDK.

## Why this shape

Firmware drivers are often tangled with a vendor HAL, which makes them hard to
test and hard to port. Here the transport is injected through `sensor_bus_t`:

```c
struct sensor_bus {
    sensor_status_t (*write)(sensor_bus_t *bus, uint8_t dev_addr, uint8_t reg,
                             const uint8_t *buf, size_t len);
    sensor_status_t (*read)(sensor_bus_t *bus, uint8_t dev_addr, uint8_t reg,
                            uint8_t *buf, size_t len);
    sensor_status_t (*delay_ms)(sensor_bus_t *bus, uint32_t ms);
    void *ctx; /* i2c/spi handle, fd, etc. */
};
```

To port the driver, implement those three callbacks for your platform (STM32
HAL I2C, Zephyr `i2c_dt_spec`, Linux `/dev/i2c-*`, etc.). The compensation and
register logic stay unchanged.

## Features

- BME280 chip-id check, soft reset, calibration read
- Configurable oversampling/filter/mode (ctrl_hum/ctrl_meas/config sequencing per datasheet)
- Integer Bosch compensation (no FPU required)
- Host-side unit tests with a fake bus (no hardware needed)
- C11, `-Wall -Wextra -Wpedantic` clean

## Build & test (host)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## Usage

```c
#include "bme280.h"

static sensor_status_t my_i2c_write(sensor_bus_t *bus, uint8_t addr, uint8_t reg,
                                    const uint8_t *buf, size_t len) { /* ... */ }
static sensor_status_t my_i2c_read (sensor_bus_t *bus, uint8_t addr, uint8_t reg,
                                    uint8_t *buf, size_t len)       { /* ... */ }
static sensor_status_t my_delay_ms (sensor_bus_t *bus, uint32_t ms)          { /* ... */ }

int main(void) {
    sensor_bus_t bus = { .write = my_i2c_write, .read = my_i2c_read,
                         .delay_ms = my_delay_ms, .ctx = &my_i2c_handle };
    bme280_t dev;
    bme280_init(&dev, &bus, BME280_I2C_ADDR_PRIMARY);
    bme280_configure(&dev, &(bme280_config_t){
        .osrs_t = BME280_OSRS_X2, .osrs_p = BME280_OSRS_X16,
        .osrs_h = BME280_OSRS_X1, .filter = BME280_FILTER_16,
        .mode = BME280_MODE_NORMAL
    });

    bme280_sample_t s;
    bme280_read_sample(&dev, &s);
    /* s.temperature_centi_c = 2534 -> 25.34 C */
}
```

## Project layout

```
include/  sensor_bus.h, bme280.h   public API
src/      bme280.c, sensor_bus.c    driver
tests/    test_bme280.c             host unit tests (fake bus)
```

## Notes

- Compensation follows the Bosch BME280 datasheet (rev 1.9, §4.2.3).
- The same bus abstraction can back an SPI transport (register read/write with
  the SPI R/W bit convention) without touching the driver.
- License: MIT.
