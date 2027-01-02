set(shared "../../main")
idf_component_register(SRCS main.cpp execution_tcp.cpp
    "${shared}/communication_host.cpp" "${shared}/inhibited_adapter.cpp"
    "${shared}/execution_channel.cpp" "${shared}/readiness_metrics.cpp"
    "../../../src/physical_controller.cpp" "../../../src/execution_session.cpp"
    INCLUDE_DIRS "." "${shared}"
    PRIV_REQUIRES allocation_core allocation_transport esp_wifi esp_netif esp_event nvs_flash
                  heap freertos log esp_timer lwip)
include("${CMAKE_CURRENT_LIST_DIR}/${shared}/diagnostics/inventory.cmake")
diagnostic_inventory(${COMPONENT_LIB})
target_compile_definitions(${COMPONENT_LIB} PRIVATE SMART_ELEVATOR_INHIBITED_BENCH=1 SMART_ELEVATOR_EXECUTION_TCP=1)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -std=c++17 -fstack-usage)
