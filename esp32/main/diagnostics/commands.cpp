#include "commands.hpp"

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
        if (!discarding_ && count) dispatch(normalize(line_.data(), count));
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
    } else if (cmd == "SYSTEM STATUS") {
        out_("Mode: COMPONENT_DIAGNOSTICS");
        out_("Controller: ESP32-S3");
        out_("Hardware outputs: DISABLED");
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
        out_("ESP32-S3 system | available (owner) | SDK running | bench verification pending");
        for (const auto& device : devices) describe(device, out_);
    } else if (cmd == "GPIO MAP") {
        out_("Template reservations only, electrical verification pending, outputs disabled");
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

} // namespace diagnostics
