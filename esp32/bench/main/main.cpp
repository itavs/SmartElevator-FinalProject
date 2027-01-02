#include "workload.hpp"
#include "driver/uart.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdio>

namespace {
using smartelevator::bench::Workload;
constexpr auto port = UART_NUM_0;
constexpr TickType_t interval = pdMS_TO_TICKS(Workload::period);
static_assert(interval > 0 && interval * 1000 == Workload::period * configTICK_RATE_HZ);

void console(Workload& run) {
    if (uart_driver_install(port,512,0,0,nullptr,0) != ESP_OK) {
        std::puts("ERROR console unavailable");
        return;
    }
    std::puts(run.report("SESSION"));
    std::puts(run.report("HELP"));
    char line[16];
    std::size_t used = 0;
    bool invalid = false;
    for (;;) {
        unsigned char c{};
        const int n = uart_read_bytes(port,&c,1,portMAX_DELAY);
        if (n != 1) return;
        if (c == '\r' || c == '\n') {
            if (used || invalid) {
                run.monitor.sampleResources();
                std::puts(run.report(invalid ? std::string_view{} : std::string_view(line,used)));
                std::fflush(stdout);
            }
            used = 0;
            invalid = false;
        } else if (used == sizeof line || c < 32 || c > 126) {
            invalid = true;
        } else line[used++] = static_cast<char>(c);
    }
}
}

extern "C" void app_main() {
    try {
        static Workload run;
        auto wake = xTaskGetTickCount();
        const auto start = esp_timer_get_time();
        try {
            for (unsigned i=0; i<Workload::turns && !run.done(); ++i) {
                if (i && xTaskDelayUntil(&wake,interval) != pdTRUE) break;
                run.monitor.woke(start + i * Workload::period * 1000);
                run.tick((esp_timer_get_time()-start)/1000);
            }
        } catch (...) { run.fail(); }
        if (!run.done()) run.fail();
        run.monitor.sampleResources();
        console(run);
    } catch (...) { std::puts("ERROR bench unavailable; motion DENIED"); }
}
