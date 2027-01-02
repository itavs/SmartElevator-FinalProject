#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace diagnostics {

struct SystemInfo {
    const char* version;
    const char* sdk;
    const char* model;
    unsigned revision, cores, configuredMHz;
    std::uint32_t configuredFlash, detectedFlash; // Zero means unknown.
    bool psramConfigured;
    std::size_t usablePsram;
    std::size_t freeHeap, minimumHeap, largestBlock, stackWatermark;
    std::uint64_t uptimeUs;
};

SystemInfo systemInfo();
using Output = void (*)(const char* line);
using Snapshot = SystemInfo (*)();

enum class Availability { planned, confirmed, unavailable, temporary, available };
enum class Verification { unverified, verified, faulted };
struct Component {
    const char* name;
    Availability availability;
    bool driver = false;
    bool initialized = false;
    Verification verification = Verification::unverified;
    bool enabled = false;
};
void describe(const Component& component, Output out);

class Lcd1602;
class Stepper;
class Servo;
class Terminal {
public:
    static constexpr std::size_t limit = 80;
    Terminal(Output out, Snapshot snapshot, Lcd1602* lcd = nullptr, Stepper* stepper = nullptr,
             Servo* servo = nullptr)
        : out_(out), snapshot_(snapshot), lcd_(lcd), stepper_(stepper), servo_(servo) {}
    void pollServo();
    void receive(char byte);
    void interrupt();
    bool pending() const { return length_ != 0; }

private:
    void dispatch(std::string_view command);
    void servoCommand(std::string_view command);
    void stepCommand(std::string_view command);
    void lcdCommand(std::string_view command, std::string_view text);
    Output out_;
    Snapshot snapshot_;
    Lcd1602* lcd_;
    Stepper* stepper_;
    Servo* servo_;
    std::array<char, limit> line_{};
    std::size_t length_ = 0;
    bool discarding_ = false;
};

} // namespace diagnostics
