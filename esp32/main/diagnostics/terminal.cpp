#include "commands.hpp"
#include "lcd1602.hpp"
#include "stepper.hpp"
#include "servo.hpp"

#include <cstdio>
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

namespace {
void line(const char* text) {
    std::puts(text);
    std::fflush(stdout);
}
} // namespace

extern "C" void app_main() {
    // Keep the boot console pins, baud and stdout. Buffer UART0 input during replies.
    constexpr auto port = UART_NUM_0;
    QueueHandle_t events = nullptr;
    if (uart_driver_install(port, 1024, 0, 20, &events, 0) != ESP_OK) {
        line("ERROR UART0 unavailable, terminal stopped");
        return;
    }
    diagnostics::Lcd1602 lcd(diagnostics::sharedBus());
    auto& servo = diagnostics::benchServo();
    diagnostics::Terminal terminal(line, diagnostics::systemInfo, &lcd, &diagnostics::benchStepper(), &servo);
    line("Component Diagnostics ready. Send HELP.");
    for (;;) {
        uart_event_t event{};
        terminal.pollServo();
        const bool active = servo.state() == diagnostics::ServoState::active;
        if (xQueueReceive(events, &event, pdMS_TO_TICKS(active ? 50 : 30000)) != pdTRUE) {
            if (!active && terminal.pending()) terminal.interrupt();
            continue;
        }
        // A saturated event queue can lose RX lengths. Reject the backlog.
        if (event.type != UART_DATA || uxQueueSpacesAvailable(events) <= 1) {
            xQueueReset(events);
            uart_flush_input(port);
            terminal.interrupt();
            continue;
        }
        while (event.size) {
            unsigned char bytes[64];
            const auto count = event.size < sizeof bytes ? event.size : sizeof bytes;
            const int n = uart_read_bytes(port, bytes, count, 0);
            if (n <= 0) {
                terminal.interrupt();
                break;
            }
            for (int i = 0; i < n; ++i) terminal.receive(static_cast<char>(bytes[i]));
            event.size -= static_cast<std::size_t>(n);
        }
    }
}
