cmake_minimum_required(VERSION 3.20)
set(COMPONENTS main)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../components/allocation_core")
set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/../sdkconfig.defaults")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(execution_bench)
if(NOT IDF_VERSION_MAJOR EQUAL 5 OR NOT IDF_VERSION_MINOR EQUAL 5 OR NOT IDF_VERSION_PATCH EQUAL 6
   OR NOT IDF_TARGET STREQUAL "esp32s3")
    message(FATAL_ERROR "Bench requires ESP-IDF 5.5.6 and ESP32-S3")
endif()
if(NOT CONFIG_ESP_CONSOLE_UART_DEFAULT OR NOT CONFIG_ESP_CONSOLE_UART_BAUDRATE EQUAL 115200
   OR CONFIG_ESP_MAIN_TASK_STACK_SIZE LESS 12288)
    message(FATAL_ERROR "Bench requires UART0 at 115200 and at least 12288 main stack bytes")
endif()
