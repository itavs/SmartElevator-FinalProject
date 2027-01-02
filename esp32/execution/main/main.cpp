#include "communication_host.hpp"
#include "execution_tcp.hpp"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sdkconfig.h"

namespace smartelevator::readiness {
namespace {
// One visit per boot. Static lifetime also covers a late task after owner timeout.
physical::Visit job{};
QueueHandle_t reply{};
void controller(void*) {
    bool denied = false;
    try { denied = denyVisit(job); } catch (...) { /* no evidence */ }
    xQueueSend(reply,&denied,0);
    vTaskDelete(nullptr);
}

bool dispatch(physical::Visit visit) {
    if (reply) return false;
    reply = xQueueCreate(1,sizeof(bool));
    if (!reply) return false;
    job = visit;
    if (xTaskCreate(controller,"deny_visit",6144,nullptr,tskIDLE_PRIORITY+2,nullptr) != pdPASS)
        return false;
    bool denied = false;
    return xQueueReceive(reply,&denied,pdMS_TO_TICKS(500)) == pdTRUE && denied;
}
} // namespace

Result<void> runExecutionPeer(transport::TcpSocket& socket) {
    return serveExecution(socket,CONFIG_BENCH_SESSION,dispatch);
}
} // namespace smartelevator::readiness

extern "C" void app_main() {
    constexpr const char* tag = "execution_bench";
    ESP_LOGI(tag,"Single execution session; sensors UNKNOWN; motion DENIED");
    try {
        auto result = smartelevator::esp32_platform::runCommunicationHost(
            {CONFIG_BENCH_SSID,CONFIG_BENCH_PASSWORD,CONFIG_BENCH_PC,CONFIG_BENCH_PORT});
        if (auto* e = std::get_if<smartelevator::Error>(&result))
            ESP_LOGE(tag,"Stopped: %s",e->message.c_str());
        else ESP_LOGI(tag,"Visit rejected; status sent; motion DENIED");
    } catch (...) { ESP_LOGE(tag,"Terminal failure; no reconnect"); }
}
