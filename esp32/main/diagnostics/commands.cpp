#include "commands.hpp"
#include "lcd1602.hpp"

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
    const char* evidence = c.availability == Availability::confirmed ? "available (owner)" :
        c.availability == Availability::unavailable ? "unavailable" : "planned";
    const char* result = c.verification == Verification::faulted ? "faulted" :
        c.verification == Verification::verified ? "verified" : "not verified";
    print(out, "%s | %s | %s | %s | %s | %s", c.name, evidence,
          c.driver ? "driver present" : "driver not implemented",
          c.initialized ? "initialized" : "not initialized", result,
          c.enabled ? "enabled" : "disabled");
}

void Terminal::interrupt() {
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
        out_(length_ == limit ? "ERROR line too long" : "ERROR invalid byte");
        length_ = 0;
        discarding_ = true;
        return;
    }
    line_[length_++] = byte;
}

void Terminal::dispatch(std::string_view cmd) {
    if (cmd.empty()) return;
    if (cmd == "PING") out_("PONG");
    else if (cmd == "HELP") {
        out_("HELP | VERSION | SYSTEM STATUS | SYSTEM INFO | MEMORY | UPTIME | COMPONENTS | GPIO MAP | PING");
        if (lcd_) out_("LCD PROBE | INIT | TEST | CLEAR | BACKLIGHT ON/OFF | LINE1/LINE2 <text> | STATUS | DEINIT");
    } else if (cmd == "LCD" || cmd.substr(0, 4) == "LCD ") {
        lcdCommand(cmd, {});
    } else if (cmd == "SYSTEM STATUS") {
        out_("Mode: COMPONENT_DIAGNOSTICS");
        out_("Controller: ESP32-S3");
        out_(lcd_ ? "Elevator actuators: DISABLED" : "Hardware outputs: DISABLED");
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
            describe(device, out_);
        }
    } else if (cmd == "GPIO MAP") {
        out_("Template reservations only, electrical verification pending, actuators disabled");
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

void Terminal::lcdCommand(std::string_view cmd, std::string_view text) {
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
