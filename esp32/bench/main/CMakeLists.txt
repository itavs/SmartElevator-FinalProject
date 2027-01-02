set(shared "../../main")
set(root "../../..")
idf_component_register(SRCS main.cpp workload.cpp
    "${shared}/inhibited_adapter.cpp" "${shared}/execution_channel.cpp"
    "${shared}/readiness_metrics.cpp" "${root}/src/physical_controller.cpp"
    "${root}/src/execution_session.cpp" "${root}/src/transport/frame.cpp"
    INCLUDE_DIRS "." "${shared}"
    PRIV_REQUIRES allocation_core esp_timer freertos heap esp_driver_uart)
include("${CMAKE_CURRENT_LIST_DIR}/${shared}/diagnostics/inventory.cmake")
diagnostic_inventory(${COMPONENT_LIB})
target_compile_definitions(${COMPONENT_LIB} PRIVATE SMART_ELEVATOR_INHIBITED_BENCH=1)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -std=c++17 -fstack-usage)
