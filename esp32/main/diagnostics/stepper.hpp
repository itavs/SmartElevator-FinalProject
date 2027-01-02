#pragma once

#include "stepper_settings.hpp"
#include <cstdint>

namespace diagnostics {
enum class StepState { idle, running, completed, stopped, released, timeout, fault, holding, expired };
enum class Direction { forward, reverse };
struct StepStatus {
    StepState state = StepState::idle;
    Direction direction = Direction::forward;
    unsigned count = 0, emitted = 0, intervalUs = motor::defaultUs;
    bool configured = false;
    bool continuous = false;
    unsigned speed = motor::defaultUs;
    Direction selected = Direction::forward;
    unsigned phase = 0;
    bool holding() const { return state == StepState::holding; }
    bool running() const { return state == StepState::running || holding(); }
    bool failed() const { return state == StepState::fault || state == StepState::timeout || state == StepState::expired; }
};

// All accesses are serialized by the platform adapter. No GPIO at construction.
struct StepIo {
    virtual std::int64_t now() = 0;
    virtual bool prepare() = 0;
    virtual bool drive(unsigned mask) = 0;
    virtual bool startTimer() = 0;
    virtual bool stopTimer() = 0;
    virtual void lock() = 0;
    virtual void unlock() = 0;
protected:
    ~StepIo() = default;
};

enum class Control { cw, ccw, resume, hold, renew, faster, slower, normal };

constexpr unsigned nextCount(unsigned n) { return n == ~0u ? n : n + 1; }

class Stepper {
public:
    explicit Stepper(StepIo& io) : io_(io) {}
    Stepper(const Stepper&) = delete;
    Stepper& operator=(const Stepper&) = delete;
    static constexpr unsigned maxSteps = 256;
    bool start(Direction direction, unsigned count, unsigned intervalUs);
    static constexpr unsigned leaseUs = 2000000;
    bool control(Control action);
    bool stop(bool release);
    StepStatus status();
    // Called under the same lock by the timer task.
    void tickLocked();
private:
    StepIo& io_;
    StepStatus status_;
    std::int64_t due_ = 0, expires_ = 0, last_ = 0;
    bool touched_ = false;
    bool finish(StepState reason);
    bool begin();
    bool overdue(std::int64_t t);
};

Stepper& benchStepper();
} // namespace diagnostics
