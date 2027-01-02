#pragma once

#include "servo_settings.hpp"
#include <cstdint>

namespace diagnostics {
enum class ServoPosition { close, center, open, toggle };
enum class ServoState { released, ready, active, fault };

constexpr unsigned servoDuty(unsigned us) {
    constexpr unsigned period = 1000000u / sg90::hz;
    return (us * (1u << sg90::bits) + period / 2) / period;
}

// Single terminal task. The platform exposes one PWM backend to this owner.
class ServoPwm {
    friend class Servo;
    bool claimed_ = false;
    virtual bool initTimer() = 0;
    virtual bool write(unsigned duty) = 0;
    virtual bool shutdown() = 0;
    virtual std::int64_t nowUs() const = 0;
protected:
    ~ServoPwm() = default;
};

class Servo {
public:
    explicit Servo(ServoPwm& pwm) : pwm_(pwm) {}
    Servo(const Servo&) = delete;
    Servo& operator=(const Servo&) = delete;
    ~Servo() { release(); }
    bool init();
    bool command(ServoPosition position);
    bool release();
    bool renew();
    bool poll(); // True when a PWM lease elapsed, including failed cleanup.
    ServoState state() const { return state_; }
    bool reserved() const { return state_ != ServoState::released; }
    unsigned pulse() const { return pulse_; }
    static constexpr std::int64_t leaseUs = 2000000;

private:
    bool fail();
    ServoPwm& pwm_;
    ServoState state_ = ServoState::released;
    unsigned pulse_ = 0;
    std::int64_t renewed_ = 0;
};

Servo& benchServo();
} // namespace diagnostics
