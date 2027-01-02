#include "stepper.hpp"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace diagnostics {
namespace {
class NativeSteps final : public StepIo {
    StaticSemaphore_t storage_{};
    SemaphoreHandle_t mutex_ = xSemaphoreCreateMutexStatic(&storage_);
    esp_timer_handle_t timer_ = nullptr;
    bool configured_ = false;
    bool armed_ = false;

    static void poll(void* arg) {
        auto& self = *static_cast<NativeSteps*>(arg);
        // Task dispatch only. Never block the timer service on terminal activity.
        if (xSemaphoreTake(self.mutex_, 0) == pdTRUE) {
            self.motor.tickLocked();
            xSemaphoreGive(self.mutex_);
        }
    }

public:
    Stepper motor{*this};
    void lock() override { xSemaphoreTake(mutex_, portMAX_DELAY); }
    void unlock() override { xSemaphoreGive(mutex_); }
    std::int64_t now() override { return esp_timer_get_time(); }

    bool prepare() override {
        if (!timer_) {
            esp_timer_create_args_t args{};
            args.callback = poll;
            args.arg = this;
            args.dispatch_method = ESP_TIMER_TASK;
            args.skip_unhandled_events = true;
            args.name = "bench-phase";
            if (esp_timer_create(&args, &timer_) != ESP_OK) return false;
        }
        if (!drive(0)) return false; // Preload output latches before enabling pads.
        if (!configured_) {
            gpio_config_t config{};
            for (int pin : diagnostics::motor::pins) config.pin_bit_mask |= 1ULL << pin;
            config.mode = GPIO_MODE_OUTPUT;
            if (gpio_config(&config) != ESP_OK) return false;
            configured_ = true;
        }
        return true;
    }

    bool drive(unsigned mask) override {
        // Adjacent half steps differ by one bit. On release attempt every low.
        bool ok = true;
        for (unsigned i = 0; i < 4; ++i) {
            const auto pin = static_cast<gpio_num_t>(diagnostics::motor::pins[i]);
            if (gpio_set_level(pin, (mask >> i) & 1u) != ESP_OK) {
                if (mask) return false;
                ok = false;
            }
        }
        return ok;
    }

    bool startTimer() override {
        armed_ = esp_timer_start_periodic(timer_, 250) == ESP_OK;
        return armed_;
    }
    bool stopTimer() override {
        if (armed_ && esp_timer_stop(timer_) != ESP_OK) return false;
        armed_ = false;
        return true;
    }
};
} // namespace

Stepper& benchStepper() {
    static NativeSteps driver;
    return driver.motor;
}
} // namespace diagnostics
