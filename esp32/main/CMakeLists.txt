set(main_sources main.cpp communication_host.cpp device_trace.cpp)
if(CONFIG_SMART_ELEVATOR_COMPONENT_DIAGNOSTICS)
    if(CONFIG_SMART_ELEVATOR_DIAGNOSTIC)
        message(FATAL_ERROR "Select only one Smart Elevator diagnostic mode")
    endif()
    if(NOT CONFIG_ESP_CONSOLE_UART_DEFAULT OR NOT CONFIG_ESP_CONSOLE_UART_BAUDRATE EQUAL 115200)
        message(FATAL_ERROR "Component Diagnostics requires default UART0 at 115200")
    endif()
    set(main_sources diagnostics/terminal.cpp diagnostics/system_info.cpp diagnostics/commands.cpp
        diagnostics/lcd1602.cpp diagnostics/idf_i2c.cpp
        diagnostics/stepper.cpp diagnostics/idf_stepper.cpp
        diagnostics/servo.cpp diagnostics/idf_servo.cpp)
endif()
# ESP-IDF expands dependencies before the configuration selects the sources.
idf_component_register(SRCS ${main_sources} INCLUDE_DIRS "."
                       PRIV_REQUIRES allocation_core allocation_transport esp_wifi esp_netif esp_event nvs_flash esp_system heap freertos log esp_timer esp_app_format lwip spi_flash esp_psram esp_driver_uart esp_driver_i2c esp_driver_gpio
                                     esp_driver_ledc esp_hw_support)
if(CONFIG_SMART_ELEVATOR_COMPONENT_DIAGNOSTICS)
    include("${CMAKE_CURRENT_LIST_DIR}/diagnostics/inventory.cmake")
    diagnostic_inventory(${COMPONENT_LIB})
endif()
set_target_properties(${COMPONENT_LIB} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
# IDF appends its C++23 default after CMAKE_CXX_STANDARD; override it explicitly.
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wpedantic -std=c++17)

# Explicit compile-only check under the same IDF directory flags. No application
# links this archive. No entry point, hardware adapter, socket or task is added.
set(execution_root "${CMAKE_CURRENT_LIST_DIR}/../..")
add_library(execution_readiness STATIC EXCLUDE_FROM_ALL
    "${execution_root}/src/physical_controller.cpp"
    "${execution_root}/src/execution_session.cpp"
    "${execution_root}/src/transport/frame.cpp")
# Drop the inherited IDF link graph only for this unlinked archive.
set_property(TARGET execution_readiness PROPERTY LINK_LIBRARIES "")
target_include_directories(execution_readiness PRIVATE "${execution_root}/include"
    "$<TARGET_PROPERTY:${COMPONENT_LIB},INCLUDE_DIRECTORIES>")
target_compile_options(execution_readiness PRIVATE -Wall -Wextra -Wpedantic -std=c++17
    -fstack-usage -fdump-lang-class)

# Optional compile-only bindings. Never add these objects to COMPONENT_LIB.
if(SMART_ELEVATOR_CHECK_CHANNEL)
    if(NOT SMART_ELEVATOR_CHECK_METRICS)
        message(FATAL_ERROR "Execution channel requires SMART_ELEVATOR_CHECK_METRICS=ON")
    endif()
    target_sources(execution_readiness PRIVATE execution_channel.cpp)
endif()
if(SMART_ELEVATOR_CHECK_METRICS)
    if(NOT SMART_ELEVATOR_CHECK_ADAPTERS)
        message(FATAL_ERROR "Readiness metrics require SMART_ELEVATOR_CHECK_ADAPTERS=ON")
    endif()
    target_sources(execution_readiness PRIVATE readiness_metrics.cpp)
endif()
if(SMART_ELEVATOR_CHECK_ADAPTERS)
    include("${CMAKE_CURRENT_LIST_DIR}/diagnostics/inventory.cmake")
    diagnostic_inventory(execution_readiness)
    target_sources(execution_readiness PRIVATE inhibited_adapter.cpp
        diagnostics/lcd1602.cpp diagnostics/idf_i2c.cpp
        diagnostics/stepper.cpp diagnostics/idf_stepper.cpp
        diagnostics/servo.cpp diagnostics/idf_servo.cpp)
endif()
