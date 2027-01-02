#include "commands.hpp"
#include "lcd1602.hpp"
#include "stepper.hpp"
#include "servo.hpp"

#include <cstdio>
#include <inttypes.h>

namespace diagnostics {
namespace {
#include "inventory.inc"

template<class... Args>
void print(Output out, const char* format, Args... args) {
    char buffer[224];
    const int n = std::snprintf(buffer, sizeof buffer, format, args...);
    out(n >= 0 && static_cast<std::size_t>(n) < sizeof buffer ? buffer : "ERROR output length");
}

void bytes(Output out, const char* label, std::uint32_t size) {
    if (size) print(out, "%s: %" PRIu32 " bytes", label, size);
    else print(out, "%s: unknown", label);
}

void showInfo(Output out, const SystemInfo& info) {
    print(out, "Chip: %s revision %u.%u", info.model, info.revision / 100, info.revision % 100);
    print(out, "CPU: %u cores, configured %u MHz", info.cores, info.configuredMHz);
    bytes(out, "Flash configured", info.configuredFlash);
    bytes(out, "Flash detected", info.detectedFlash);
    if (!info.psramConfigured) out("PSRAM: disabled, physical capacity unknown");
    else if (info.usablePsram) print(out, "PSRAM initialized: %zu bytes", info.usablePsram);
    else out("PSRAM: configured, unavailable");
    out("Interface: UART0 115200 8N1");
}

// Normalize ASCII in place only after enforcing the raw input bound.
std::string_view normalize(char* data, std::size_t length) {
    std::size_t used = 0;
    bool space = false;
    for (std::size_t i = 0; i < length; ++i) {
        const char c = data[i];
        if (c == ' ' || c == '\t') {
            space = used != 0;
            continue;
        }
        if (space) data[used++] = ' ';
        space = false;
        data[used++] = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
    }
    return {data, used};
}
} // namespace

void describe(const Component& c, Output out) {
    const char* evidence = c.availability == Availability::confirmed ? "bench tested (operator history)" :
        c.availability == Availability::available ? "available (owner), untested" :
        c.availability == Availability::temporary ? "temporarily unavailable" :
        c.availability == Availability::unavailable ? "unavailable" : "availability unconfirmed";
    const char* result = c.verification == Verification::faulted ? "faulted" :
        c.verification == Verification::verified ? "verified" : "not verified live";
    const char* driver = c.driver ? "driver present" :
        c.availability == Availability::confirmed ? "driver not loaded" : "driver not implemented";
    const bool unknown = c.verification == Verification::faulted &&
                         std::string_view(c.name).substr(0, 6) == "servo ";
    print(out, "%s | %s | %s | %s | %s | %s", c.name, evidence, driver,
          c.initialized ? "initialized" : "not initialized", result,
          unknown ? "output unknown" : c.enabled ? "enabled" : "disabled");
}

void Terminal::pollServo() {
    if (servo_ && servo_->poll())
        out_(servo_->reserved() ? "ERROR servo cleanup failed, isolate and retry SERVO RELEASE" :
                                 "SERVO expired, PWM released, door position unknown");
}

void Terminal::interrupt() {
    if (servo_ && servo_->reserved()) servoCommand("RELEASE");
    if (stepper_ && stepper_->status().running()) stepper_->stop(false);
    length_ = 0;
    discarding_ = true;
    out_("ERROR input interrupted, send newline to resync");
}

void Terminal::receive(char byte) {
    if (byte == '\r' || byte == '\n') {
        const auto count = length_;
        length_ = 0;
        if (!discarding_ && count) {
            // Normalize a copy. LINE payload starts after exactly one separator.
            auto copy = line_;
            const auto command = normalize(copy.data(), count);
            const auto prefix = command.substr(0, 9);
            if ((prefix == "LCD LINE1" || prefix == "LCD LINE2") &&
                (command.size() == 9 || command[9] == ' ')) {
                std::string_view raw(line_.data(), count);
                auto verb = raw.find_first_not_of(" \t");
                auto arg = raw.find_first_not_of(" \t", verb + 3);
                const auto end = arg + 5;
                lcdCommand(prefix, end < count ? raw.substr(end + 1) : std::string_view{});
            } else dispatch(command);
        }
        discarding_ = false;
        return;
    }
    if (discarding_) return;
    if (length_ == limit || (byte != '\t' && (byte < ' ' || byte > '~'))) {
        if (stepper_ && stepper_->status().running()) stepper_->stop(false);
        if (servo_ && servo_->reserved()) servoCommand("RELEASE");
        out_(length_ == limit ? "ERROR line too long" : "ERROR invalid byte");
        length_ = 0;
        discarding_ = true;
        return;
    }
    line_[length_++] = byte;
}

void Terminal::dispatch(std::string_view cmd) {
    pollServo();
    if (cmd.empty()) return;
    if (cmd == "PING") out_("PONG");
    else if (cmd == "HELP") {
        out_("HELP | VERSION | SYSTEM STATUS | SYSTEM INFO | MEMORY | UPTIME | COMPONENTS | GPIO MAP | PING");
        if (lcd_) out_("LCD PROBE | INIT | TEST | CLEAR | BACKLIGHT ON/OFF | LINE1/LINE2 <text> | STATUS | DEINIT");
        if (stepper_) stepCommand("HELP");
        if (servo_) servoCommand("HELP");
    } else if (servo_ && cmd.substr(0, 6) == "SERVO ") {
        servoCommand(cmd.substr(6));
    } else if (servo_ && servo_->reserved() && (cmd == "STOP" || cmd == "RELEASE")) {
        servoCommand("RELEASE");
    } else if (stepper_ && (cmd == "STEPPER" || cmd.substr(0, 8) == "STEPPER " ||
                            cmd == "STOP" || cmd == "RELEASE" || cmd == "STATUS" ||
                            cmd == "CW" || cmd == "CCW" || cmd == "START" || cmd == "HOLD" ||
                            cmd == "NORMAL" || cmd == "FAST" || cmd == "SLOW")) {
        stepCommand(cmd.substr(0, 8) == "STEPPER " ? cmd.substr(8) : cmd);
    } else if (cmd == "LCD" || cmd.substr(0, 4) == "LCD ") {
        lcdCommand(cmd, {});
    } else if (cmd == "SYSTEM STATUS") {
        out_("Mode: COMPONENT_DIAGNOSTICS");
        out_("Controller: ESP32-S3");
        out_((lcd_ || servo_) ? "Elevator actuators: DISABLED" : "Hardware outputs: DISABLED");
        out_("Motion authorization: DENIED");
        out_("System status: READY");
    } else if (cmd == "VERSION") {
        const auto info = snapshot_();
        print(out_, "Firmware: %s | ESP-IDF: %s", info.version, info.sdk);
    } else if (cmd == "SYSTEM INFO") showInfo(out_, snapshot_());
    else if (cmd == "MEMORY") {
        const auto info = snapshot_();
        print(out_, "Internal 8-bit heap (bytes): free=%zu minimum=%zu largest=%zu",
              info.freeHeap, info.minimumHeap, info.largestBlock);
        print(out_, "Terminal task stack high-water mark (bytes): %zu", info.stackWatermark);
    } else if (cmd == "UPTIME") {
        print(out_, "Uptime (us): %" PRIu64, snapshot_().uptimeUs);
    } else if (cmd == "COMPONENTS") {
        out_("ESP32-S3 system | available (owner) | SDK running | console qualified in 10D.1");
        for (auto device : devices) {
            if (lcd_ && std::string_view(device.name).substr(0, 4) == "lcd ") {
                device.driver = true;
                device.initialized = device.enabled = lcd_->ready();
                if (lcd_->fault()) device.verification = Verification::faulted;
            }
            if (stepper_ && std::string_view(device.name).substr(0, 8) == "stepper ") {
                const auto state = stepper_->status();
                device.driver = true;
                device.initialized = state.configured;
                device.enabled = state.running();
                if (state.failed()) device.verification = Verification::faulted;
            }
            if (servo_ && std::string_view(device.name).substr(0, 6) == "servo ") {
                device.driver = true;
                device.enabled = servo_->state() == ServoState::active;
                device.initialized = device.enabled || servo_->state() == ServoState::ready;
                if (servo_->state() == ServoState::fault) device.verification = Verification::faulted;
            }
            describe(device, out_);
        }
    } else if (cmd == "GPIO MAP") {
        out_("Template reservations only, electrical verification pending, elevator motion DENIED");
        for (const auto* pin : pins) out_(pin);
    } else {
        const auto verb = cmd.substr(0, cmd.find(' '));
        for (const auto* known : {"HELP", "VERSION", "SYSTEM", "MEMORY", "UPTIME", "COMPONENTS", "GPIO", "PING"}) {
            if (verb == known) {
                out_("ERROR invalid arguments, see HELP");
                return;
            }
        }
        out_("ERROR unknown command, see HELP");
    }
}

void Terminal::servoCommand(std::string_view cmd) {
    if (cmd == "HELP") {
        out_("SERVO INIT | OPEN | CLOSE | CENTER | TOGGLE | STATUS | STOP | RELEASE | HELP");
        return out_("SERVO RENEW every 500 ms while commanding PWM. STOP releases PWM, no brake.");
    }
    if (cmd == "STATUS") {
        const auto state = servo_->state();
        const char* label = state == ServoState::fault ? "fault, output unknown" :
            state == ServoState::active ? "PWM commanded" :
            state == ServoState::ready ? "ready, no pulse" : "released";
        print(out_, "SERVO %s | GPIO%u | %u Hz | %u bits | door position unknown | elevator motion DENIED",
              label, sg90::gpio, sg90::hz, sg90::bits);
        if (servo_->pulse()) print(out_, "Commanded pulse: %u us", servo_->pulse());
        return;
    }
    if (cmd == "STOP" || cmd == "RELEASE") {
        return out_(servo_->release() ? "OK servo released, door position unknown" :
                    "ERROR servo cleanup failed, isolate and retry SERVO RELEASE");
    }
    if (cmd == "RENEW")
        return out_(servo_->renew() ? "OK servo renewed" : "ERROR servo PWM inactive");
    if (cmd == "INIT") {
        if (servo_->state() == ServoState::fault) return out_("ERROR servo fault, inspect before RELEASE");
        if (servo_->reserved()) return out_("OK servo already initialized, unchanged");
        if (lcd_ && (lcd_->attached() || lcd_->fault())) return out_("ERROR LCD DEINIT required");
        if (stepper_ && (stepper_->status().running() || stepper_->status().failed()))
            return out_("ERROR release stepper first");
        return out_(servo_->init() ? "OK servo ready, no pulse" : "ERROR servo initialization failed, inspect before RELEASE");
    }
    ServoPosition target;
    if (cmd == "CLOSE") target = ServoPosition::close;
    else if (cmd == "CENTER") target = ServoPosition::center;
    else if (cmd == "OPEN") target = ServoPosition::open;
    else if (cmd == "TOGGLE") target = ServoPosition::toggle;
    else return out_("ERROR invalid servo command, see SERVO HELP");
    if (!servo_->reserved()) return out_("ERROR SERVO INIT required");
    if (!servo_->command(target)) return out_("ERROR servo command failed, inspect before RELEASE");
    print(out_, "OK servo commanded %u us, door position unknown", servo_->pulse());
}

void Terminal::stepCommand(std::string_view cmd) {
    if (cmd == "HELP") {
        out_("STEPPER STEP FWD|REV <count> [interval_us] | STEPPER STOP | RELEASE | STATUS");
        out_("CW | CCW | START resume | HOLD energized | FAST | SLOW | NORMAL | STOP | STATUS | HELP");
        return out_("Unloaded bench only. STEPPER RENEW every 500 ms (lease 2 s). No brake.");
    }
    if (cmd == "STOP" || cmd == "RELEASE") {
        if (!stepper_->stop(cmd == "RELEASE")) return out_("ERROR check STEPPER STATUS and isolation");
        return out_("OK cancelled, zero output requested, physical state unknown");
    }
    if (cmd == "STATUS") {
        const auto s = stepper_->status();
        constexpr const char* labels[]{"idle", "running", "completed", "stopped", "released", "timeout", "fault", "holding", "expired"};
        // RPM rounded to hundredths. The assumed gearing is not a measurement.
        const auto divisor = 4096u * s.speed;
        const unsigned rpm = static_cast<unsigned>((6000000000ULL + divisor / 2) / divisor);
        print(out_, "Continuous setting %s | %u us | estimated RPM %u.%02u | mechanical direction unverified",
              s.selected == Direction::forward ? "CW" : "CCW", s.speed, rpm / 100, rpm % 100);
        if (s.continuous) {
            return print(out_, "STEPPER %s | continuous %s | phase commands %u | interval %u us | position unknown | elevator motion DENIED",
                         labels[static_cast<unsigned>(s.state)], s.direction == Direction::forward ? "CW" : "CCW",
                         s.emitted, s.intervalUs);
        }
        print(out_, "STEPPER %s | %s | phase commands %u/%u | interval %u us | position unknown | elevator motion DENIED",
              labels[static_cast<unsigned>(s.state)], s.direction == Direction::forward ? "FWD" : "REV",
              s.emitted, s.count, s.intervalUs);
        return;
    }
    if (servo_ && servo_->reserved()) return out_("ERROR SERVO RELEASE required");
    static constexpr struct { std::string_view name; Control action; } controls[] = {
        {"CW", Control::cw}, {"CCW", Control::ccw}, {"START", Control::resume},
        {"FAST", Control::faster}, {"SLOW", Control::slower}, {"NORMAL", Control::normal},
        {"HOLD", Control::hold}, {"RENEW", Control::renew}
    };
    for (const auto& entry : controls) {
        if (cmd != entry.name) continue;
        if (lcd_ && (lcd_->attached() || lcd_->fault())) return out_("ERROR LCD DEINIT required");
        if (!stepper_->control(entry.action)) {
            if (stepper_->status().failed()) return out_("ERROR stepper fault or expired lease, inspect before RELEASE");
            return out_("ERROR incompatible state or no active phase");
        }
        if (cmd == "RENEW") return out_("OK lease renewed");
        if (cmd == "HOLD") out_("OK holding energized phase, no brake");
        else out_("OK stepper control");
        return stepCommand("STATUS");
    }
    const auto invalid = "ERROR STEPPER STEP FWD|REV 1..256 [1000..10000 us in 250 us increments]";
    const bool forward = cmd.substr(0, 9) == "STEP FWD ";
    if (!forward && cmd.substr(0, 9) != "STEP REV ") return out_(invalid);
    cmd.remove_prefix(9);
    const auto number = [](std::string_view token, unsigned& value) {
        if (token.empty() || token.size() > 5) return false;
        value = 0;
        for (char c : token) {
            if (c < '0' || c > '9') return false;
            value = value * 10 + (c - '0');
        }
        return true;
    };
    unsigned count = 0, interval = motor::defaultUs;
    const auto split = cmd.find(' ');
    if (!number(cmd.substr(0, split), count) ||
        (split != cmd.npos && !number(cmd.substr(split + 1), interval))) return out_(invalid);
    if (lcd_ && (lcd_->attached() || lcd_->fault())) return out_("ERROR LCD DEINIT required");
    if (!stepper_->start(forward ? Direction::forward : Direction::reverse, count, interval)) {
        const auto s = stepper_->status();
        if (s.failed()) return out_("ERROR stepper fault or timeout, inspect before RELEASE");
        return out_(s.running() ? "ERROR stepper busy" : invalid);
    }
    out_("OK bounded step sequence accepted, position unknown");
}

void Terminal::lcdCommand(std::string_view cmd, std::string_view text) {
    if (servo_ && servo_->reserved() && cmd != "LCD STATUS") return out_("ERROR SERVO RELEASE required");
    if (stepper_ && cmd != "LCD STATUS") {
        const auto state = stepper_->status();
        if (state.running() || state.failed()) return out_("ERROR release stepper first");
    }
    if (!lcd_) return out_("ERROR LCD unavailable");
    if (cmd == "LCD STATUS") {
        print(out_, "LCD: %s | device: %s | backlight command: %s | visual verification pending",
              lcd_->fault() ? "fault" : lcd_->ready() ? "initialized" : "inactive",
              lcd_->attached() ? "registered" : "released",
              !lcd_->ready() ? "unknown" : lcd_->light() ? "on" : "off");
        return;
    }
    Result r = Result::invalid;
    const char* reply = "OK LCD transfer, visual verification pending";
    if (cmd == "LCD PROBE") {
        r = lcd_->probe();
        reply = "ACK 0x27, identity and display unverified";
    } else if (cmd == "LCD INIT") r = lcd_->init();
    else if (cmd == "LCD TEST") {
        reply = lcd_->nextFullPattern() ? "OK pattern 2, inspect both 16-column rows" :
                                         "OK pattern 1, inspect both rows";
        r = lcd_->test();
    } else if (cmd == "LCD CLEAR") r = lcd_->clear();
    else if (cmd == "LCD BACKLIGHT ON" || cmd == "LCD BACKLIGHT OFF")
        r = lcd_->backlight(cmd == "LCD BACKLIGHT ON");
    else if (cmd == "LCD LINE1" || cmd == "LCD LINE2")
        r = lcd_->line(cmd == "LCD LINE1" ? 0 : 1, text);
    else if (cmd == "LCD DEINIT") {
        r = lcd_->deinit();
        reply = "OK LCD released, physical state unverified";
    }
    switch (r) {
    case Result::ok:       return out_(reply);
    case Result::missing:  return out_("ERROR LCD no ACK at 0x27");
    case Result::timeout:  return out_("ERROR LCD I2C timeout");
    case Result::io:       return out_("ERROR LCD I2C transfer or setup failed");
    case Result::invalid:  return out_("ERROR LCD invalid command, text or mapping");
    case Result::busy:     return out_("ERROR LCD device busy");
    case Result::notReady: return out_("ERROR LCD INIT required");
    case Result::cleanup:  return out_("ERROR LCD cleanup failed, retry LCD DEINIT");
    }
}

} // namespace diagnostics
