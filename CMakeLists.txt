cmake_minimum_required(VERSION 3.16)
project(embedded_sensor_hal C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(BUILD_TESTS "Build host-side unit tests" ON)

add_library(sensor_hal
    src/bme280.c
    src/sensor_bus.c
)
target_include_directories(sensor_hal PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(sensor_hal PRIVATE -Wall -Wextra -Wpedantic)

if(BUILD_TESTS)
    enable_testing()
    add_executable(test_bme280 tests/test_bme280.c tests/test_main.c)
    target_link_libraries(test_bme280 PRIVATE sensor_hal)
    target_include_directories(test_bme280 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_options(test_bme280 PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME bme280 COMMAND test_bme280)
endif()
