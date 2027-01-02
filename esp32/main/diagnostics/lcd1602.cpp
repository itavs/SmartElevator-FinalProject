#include "lcd1602.hpp"
#include "bus_settings.hpp"

namespace diagnostics {
bool Backpack::valid() const {
    unsigned seen = 0;
    for (unsigned index : {rs, rw, enable, light, data[0], data[1], data[2], data[3]}) {
        if (index >= 8 || (seen & (1u << index))) return false;
        seen |= 1u << index;
    }
    return true;
}

Result Lcd1602::track(Result r) {
    if (r != Result::ok) {
        ready_ = false;
        fault_ = true; // Even a single lost edge invalidates the four-bit phase.
    }
    return r;
}

Result Lcd1602::probe() {
    if (!pins_.valid()) return track(Result::invalid);
    const auto r = bus_.attach(device_, lcdAddress);
    return track(r == Result::ok ? bus_.probe(device_) : r);
}

std::uint8_t Lcd1602::lamp(bool on) const {
    return on == pins_.lightActiveHigh ? (1u << pins_.light) : 0;
}

Result Lcd1602::pulse(unsigned nibble, bool data) {
    // RW stays low. Each output byte occupies nine bus clocks at 100 kHz.
    std::uint8_t base = lamp(light_);
    if (data) base |= 1u << pins_.rs;
    for (unsigned i = 0; i < 4; ++i)
        if (nibble & (1u << i)) base |= 1u << pins_.data[i];
    const std::uint8_t edges[]{base, static_cast<std::uint8_t>(base | (1u << pins_.enable)), base};
    return track(bus_.write(device_, edges, sizeof edges));
}

Result Lcd1602::send(std::uint8_t value, bool data) {
    auto r = pulse(value >> 4, data);
    if (r == Result::ok) r = pulse(value & 15, data);
    if (r == Result::ok) bus_.delayUs(!data && value == 1 ? 3000 : 100);
    return r;
}

Result Lcd1602::init() {
    ready_ = false;
    auto r = probe();
    if (r != Result::ok) return r;
    light_ = true;
    const auto idle = lamp(light_);
    r = track(bus_.write(device_, &idle, 1));
    if (r != Result::ok) return r;
    bus_.delayUs(50000);
    for (unsigned pause : {5000u, 200u, 200u}) {
        r = pulse(3, false);
        if (r != Result::ok) return r;
        bus_.delayUs(pause);
    }
    r = pulse(2, false);
    if (r != Result::ok) return r;
    bus_.delayUs(200);
    // Two rows, display off, clear, increment without shift, display on.
    for (auto command : {0x28, 0x08, 0x01, 0x06, 0x0c}) {
        r = send(command);
        if (r != Result::ok) return r;
    }
    ready_ = true;
    fault_ = false;
    full_ = false;
    return Result::ok;
}

Result Lcd1602::clear() {
    return ready_ ? send(1) : Result::notReady;
}

Result Lcd1602::backlight(bool on) {
    if (!ready_) return Result::notReady;
    const auto idle = lamp(on);
    const auto r = track(bus_.write(device_, &idle, 1));
    if (r == Result::ok) light_ = on;
    return r;
}

Result Lcd1602::line(unsigned row, std::string_view text) {
    if (row > 1 || text.empty() || text.size() > 16) return Result::invalid;
    for (char c : text) if (c < ' ' || c > '~') return Result::invalid;
    if (!ready_) return Result::notReady;
    auto r = send(row == 0 ? 0x80 : 0xc0);
    for (unsigned i = 0; i < 16 && r == Result::ok; ++i)
        r = send(i < text.size() ? text[i] : ' ', true);
    return r;
}

Result Lcd1602::test() {
    auto r = line(0, full_ ? "1234567890ABCDEF" : "SmartElevator");
    if (r == Result::ok) r = line(1, full_ ? "FEDCBA0987654321" : "LCD TEST 123456");
    if (r == Result::ok) full_ = !full_;
    return r;
}

Result Lcd1602::deinit() {
    const auto off = ready_ ? backlight(false) : Result::ok;
    ready_ = false;
    const auto removed = bus_.detach(device_);
    fault_ = removed != Result::ok || off != Result::ok;
    return removed != Result::ok ? removed : off;
}
} // namespace diagnostics
