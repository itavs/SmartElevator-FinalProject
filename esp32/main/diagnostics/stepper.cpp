#include "stepper.hpp"

namespace diagnostics {
namespace {
struct Guard {
    StepIo& io;
    explicit Guard(StepIo& target) : io(target) { io.lock(); }
    ~Guard() { io.unlock(); }
};
}

StepStatus Stepper::status() {
    Guard guard(io_);
    return status_;
}

bool Stepper::finish(StepState reason) {
    // Invalidate pending callbacks even if timer cancellation or release fails.
    status_.state = reason;
    if (touched_) {
        const bool low = io_.drive(0);
        const bool stopped = io_.stopTimer();
        if (!low || !stopped) status_.state = StepState::fault;
    }
    return status_.state != StepState::fault;
}

bool Stepper::stop(bool release) {
    Guard guard(io_);
    if (!release && status_.failed()) return finish(status_.state);
    return finish(release ? StepState::released : StepState::stopped);
}

bool Stepper::start(Direction direction, unsigned count, unsigned intervalUs) {
    Guard guard(io_);
    if (status_.running() || status_.failed() || !count || count > maxSteps ||
        intervalUs < motor::minUs || intervalUs > motor::maxUs ||
        (intervalUs - motor::minUs) % motor::incrementUs != 0) return false;
    status_.continuous = false;
    status_.direction = direction;
    status_.count = count;
    status_.intervalUs = intervalUs;
    return begin();
}

bool Stepper::begin() {
    touched_ = true;
    status_.state = StepState::running;
    status_.emitted = 0;
    if (!io_.prepare()) return finish(StepState::fault);
    status_.configured = true;
    last_ = io_.now();
    due_ = last_ + status_.intervalUs;
    expires_ = last_ + (status_.continuous ? leaseUs :
        (status_.count + 1) * status_.intervalUs + 250000);
    if (!io_.startTimer()) return finish(StepState::fault);
    return true;
}

// Called with the same lock from the console and timer. A late heartbeat
// cannot revive a lease even if the timer task has not run yet.
bool Stepper::overdue(std::int64_t t) {
    if (t < last_ || t >= expires_ || (!status_.holding() && t >= due_ + status_.intervalUs)) {
        finish(status_.continuous && t >= expires_ ? StepState::expired : StepState::timeout);
        return true;
    }
    last_ = t;
    return false;
}

bool Stepper::control(Control action) {
    Guard guard(io_);
    auto& s = status_;
    const auto t = io_.now();
    if (s.failed() || (s.running() && (overdue(t) || !s.continuous))) return false;
    switch (action) {
    case Control::renew:
        if (!s.running()) return false;
        expires_ = t + leaseUs;
        return true;
    case Control::hold:
        if (!s.running() || !s.emitted) return false;
        s.state = StepState::holding;
        return true;
    case Control::faster:
        if (s.speed > motor::minUs) s.speed -= motor::incrementUs;
        break;
    case Control::slower:
        if (s.speed < motor::maxUs) s.speed += motor::incrementUs;
        break;
    case Control::normal:
        s.speed = motor::defaultUs;
        break;
    case Control::cw:
    case Control::ccw:
    case Control::resume:
        if (action != Control::resume)
            s.selected = action == Control::cw ? Direction::forward : Direction::reverse;
        s.direction = s.selected;
        if (!s.running()) {
            s.continuous = true;
            s.count = 0;
            s.intervalUs = s.speed;
            return begin();
        }
        if (s.holding()) {
            s.state = StepState::running;
            due_ = t + s.intervalUs;
        }
        return true;
    }
    // Keep the already scheduled phase. Apply the new spacing after it.
    if (s.running()) s.intervalUs = s.speed;
    return true;
}

void Stepper::tickLocked() {
    if (!status_.running()) return;
    const auto t = io_.now();
    if (overdue(t) || status_.holding()) return;
    if (t < due_) return;
    if (!status_.continuous && status_.emitted == status_.count) {
        finish(StepState::completed);
        return;
    }
    // Phase cursor is independent of the saturating telemetry counter.
    const auto delta = status_.direction == Direction::forward ? 1u : 7u;
    const auto index = !status_.continuous && !status_.emitted ? 0u :
        (status_.phase + delta) % 8;
    if (!io_.drive(motor::phases[index])) {
        finish(StepState::fault);
        return;
    }
    status_.phase = index;
    status_.emitted = nextCount(status_.emitted);
    due_ = io_.now() + status_.intervalUs;
}
} // namespace diagnostics
