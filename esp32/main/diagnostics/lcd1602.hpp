#pragma once

#include "i2c_bus.hpp"
#include <array>
#include <string_view>

namespace diagnostics {
// Provisional PCF8574 bit indices. Confirm traces and polarity before a bench test.
struct Backpack {
    unsigned rs = 0, rw = 1, enable = 2, light = 3;
    std::array<unsigned, 4> data{4, 5, 6, 7};
    bool lightActiveHigh = true;
    bool valid() const;
};

class Lcd1602 {
public:
    explicit Lcd1602(I2cBus& bus, Backpack pins = {}) : bus_(bus), pins_(pins) {}
    Result probe();
    Result init();
    Result clear();
    Result backlight(bool on);
    Result line(unsigned row, std::string_view text);
    Result test();
    Result deinit();
    bool ready() const { return ready_; }
    bool fault() const { return fault_; }
    bool attached() const { return device_.handle != nullptr; }
    bool light() const { return light_; }
    bool nextFullPattern() const { return full_; }

private:
    I2cBus& bus_;
    const Backpack pins_;
    Device device_;
    bool ready_ = false, fault_ = false, light_ = false, full_ = false;
    Result track(Result result);
    std::uint8_t lamp(bool on) const;
    Result pulse(unsigned nibble, bool data);
    Result send(std::uint8_t value, bool data = false);
};
} // namespace diagnostics
