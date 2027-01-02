#include "servo.hpp"

namespace diagnostics {
bool Servo::init() {
    if (reserved()) return state_ != ServoState::fault;
    if (pwm_.claimed_) return false;
    pwm_.claimed_ = true;
    if (!pwm_.initTimer()) return fail();
    state_ = ServoState::ready;
    return true;
}

bool Servo::fail() {
    // Keep the claim latched until explicit successful cleanup.
    state_ = ServoState::fault;
    pulse_ = 0;
    pwm_.shutdown();
    return false;
}

bool Servo::command(ServoPosition position) {
    if (poll() || (state_ != ServoState::ready && state_ != ServoState::active)) return false;
    unsigned target;
    switch (position) {
    case ServoPosition::close: target = sg90::closeUs; break;
    case ServoPosition::center: target = sg90::centerUs; break;
    case ServoPosition::open: target = sg90::openUs; break;
    case ServoPosition::toggle:
        target = pulse_ == sg90::closeUs ? sg90::openUs : sg90::closeUs;
        break;
    default: return false;
    }
    if (!pwm_.write(servoDuty(target))) return fail();
    pulse_ = target;
    renewed_ = pwm_.nowUs();
    state_ = ServoState::active;
    return true;
}

bool Servo::release() {
    if (!reserved()) return true;
    pulse_ = 0;
    if (!pwm_.shutdown()) {
        state_ = ServoState::fault;
        return false;
    }
    pwm_.claimed_ = false;
    state_ = ServoState::released;
    return true;
}

bool Servo::poll() {
    if (state_ != ServoState::active) return false;
    const auto now = pwm_.nowUs();
    if (now >= renewed_ && now - renewed_ < leaseUs) return false;
    release();
    return true;
}

bool Servo::renew() {
    if (state_ != ServoState::active || poll()) return false;
    renewed_ = pwm_.nowUs();
    return true;
}
} // namespace diagnostics
