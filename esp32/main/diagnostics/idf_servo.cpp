#include "servo.hpp"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_private/esp_gpio_reserve.h"
#include "esp_timer.h"

namespace diagnostics {
namespace {
// This image has one LEDC user. Do not share this timer with another channel.
constexpr auto speed = LEDC_LOW_SPEED_MODE;
constexpr auto timer = static_cast<ledc_timer_t>(sg90::timer);
constexpr auto channel = static_cast<ledc_channel_t>(sg90::channel);
constexpr auto pin = static_cast<gpio_num_t>(sg90::gpio);
constexpr auto mask = 1ULL << sg90::gpio;

class NativePwm final : public ServoPwm {
    bool timerOwned_ = false;
    bool channelTouched_ = false;

    std::int64_t nowUs() const override { return esp_timer_get_time(); }

    bool initTimer() override {
        if (timerOwned_ || channelTouched_ || esp_gpio_is_reserved(mask)) return false;
        ledc_timer_config_t config{};
        config.speed_mode = speed;
        config.timer_num = timer;
        config.freq_hz = sg90::hz;
        config.duty_resolution = static_cast<ledc_timer_bit_t>(sg90::bits);
        config.clk_cfg = LEDC_AUTO_CLK;
        timerOwned_ = ledc_timer_config(&config) == ESP_OK;
        return timerOwned_ && ledc_get_freq(speed, timer) == sg90::hz;
    }

    bool write(unsigned duty) override {
        if (!timerOwned_) return false;
        if (!channelTouched_) {
            if (esp_gpio_is_reserved(mask)) return false;
            // Route the channel only on an explicit position command.
            ledc_channel_config_t config{};
            config.gpio_num = pin;
            config.speed_mode = speed;
            config.channel = channel;
            config.timer_sel = timer;
            config.intr_type = LEDC_INTR_DISABLE;
            config.duty = duty;
            channelTouched_ = true;
            return ledc_channel_config(&config) == ESP_OK;
        }
        return ledc_set_duty(speed, channel, duty) == ESP_OK &&
               ledc_update_duty(speed, channel) == ESP_OK;
    }

    bool shutdown() override {
        bool ok = true;
        if (channelTouched_) {
            ok = ledc_stop(speed, channel, 0) == ESP_OK;
            // Disconnect the matrix via a low GPIO latch, then disable output.
            // gpio_reset_pin would enable a pull-up. Match IDF 5.5.6's LEDC reservation.
            const bool detached = gpio_set_level(pin, 0) == ESP_OK &&
                                  gpio_set_direction(pin, GPIO_MODE_OUTPUT) == ESP_OK;
            gpio_config_t off{};
            off.pin_bit_mask = mask;
            off.mode = GPIO_MODE_DISABLE;
            off.pull_down_en = GPIO_PULLDOWN_ENABLE;
            const bool disabled = gpio_config(&off) == ESP_OK;
            if (detached && disabled && ok) {
                esp_gpio_revoke(mask);
                channelTouched_ = false;
            } else {
                ok = false;
            }
        }
        if (timerOwned_) {
            if (ledc_timer_pause(speed, timer) != ESP_OK) return false;
            if (channelTouched_) return false;
            ledc_timer_config_t config{};
            config.speed_mode = speed;
            config.timer_num = timer;
            config.deconfigure = true;
            if (ledc_timer_config(&config) != ESP_OK) return false;
            timerOwned_ = false;
        }
        return ok;
    }
};
} // namespace

Servo& benchServo() {
    static NativePwm pwm;
    static Servo servo(pwm);
    return servo;
}
} // namespace diagnostics
