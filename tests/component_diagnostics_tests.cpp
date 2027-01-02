#include "commands.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

namespace {
using namespace diagnostics;
std::vector<std::string> lines;
int cases = 0, assertions = 0, failures = 0;
bool initializedPsram = false;
void capture(const char* text) { lines.emplace_back(text); }
SystemInfo fixture() {
    return {"host-fixture", "fixture-sdk", "ESP32-S3", 102, 2, 160,
            8388608, initializedPsram ? 0u : 16777216u, initializedPsram,
            initializedPsram ? 1024u : 0u, 111, 99, 80, 42, 5000000000ULL};
}
void check(bool condition, int location) {
    ++assertions;
    if (!condition) {
        std::cerr << "Failure in case " << cases << " at line " << location << '\n';
        ++failures;
    }
}
#define CHECK(test) check((test), __LINE__)
void send(Terminal& terminal, std::string_view text) {
    for (char c : text) terminal.receive(c);
}
void scenario(std::string_view text) {
    ++cases;
    lines.clear();
    Terminal terminal(capture, fixture);
    send(terminal, text);
}
bool has(std::string_view part) {
    return std::any_of(lines.begin(), lines.end(), [part](const auto& s) {
        return s.find(part) != std::string::npos;
    });
}
} // namespace

int main() {
    scenario("help\r");
    for (auto name : {"HELP", "VERSION", "SYSTEM STATUS", "SYSTEM INFO", "MEMORY",
                      "UPTIME", "COMPONENTS", "GPIO MAP", "PING"}) CHECK(has(name));
    scenario("VERSION\n");
    CHECK(has("host-fixture"));
    CHECK(has("fixture-sdk"));
    scenario("\t sYsTEM   stAtus \r\n");
    CHECK(lines.size() == 5);
    CHECK(has("COMPONENT_DIAGNOSTICS"));
    CHECK(has("Hardware outputs: DISABLED"));
    CHECK(has("Motion authorization: DENIED"));
    CHECK(has("READY"));
    scenario("SYSTEM\tINFO\n");
    for (auto part : {"revision 1.2", "2 cores", "160 MHz", "configured: 8388608",
                      "detected: 16777216", "physical capacity unknown", "UART0 115200"}) CHECK(has(part));
    initializedPsram = true;
    scenario("SYSTEM INFO\n");
    CHECK(has("initialized: 1024"));
    CHECK(has("detected: unknown"));
    scenario("MEMORY\n");
    CHECK(has("free=111 minimum=99 largest=80"));
    CHECK(has("mark (bytes): 42"));
    scenario("UPTIME\r");
    CHECK(has("5000000000"));
    scenario("COMPONENTS\n");
    CHECK(has("ESP32-S3 system | available (owner)"));
    CHECK(has("distance VL53L0X | temporarily unavailable"));
    CHECK(has("HX711 loadCell | unavailable"));
    CHECK(has("seven-segment 5161AS | available (owner), untested | driver not implemented"));
    for (auto part : {"SG90", "LCD1602", "VL53L0X", "28BYJ-48 ULN2003", "statusLeds",
                      "limits", "reed", "emergency"}) CHECK(has(part));
    CHECK(lines.size() == 11);
    for (const auto& s : lines) {
        if (s.find("ESP32-S3") == 0) continue;
        CHECK(s.find("not initialized | not verified live | disabled") != std::string::npos);
        if (s.find("stepper ") == 0 || s.find("lcd ") == 0 || s.find("servo ") == 0)
            CHECK(s.find("bench tested (operator history) | driver not loaded") != std::string::npos);
        else
            CHECK(s.find("driver not implemented") != std::string::npos);
    }
    scenario("GPIO MAP\n");
    CHECK(lines.size() == 24);
    for (auto part : {"reservations only", "stepper.IN1 = GPIO 5", "servo.PWM = GPIO 4",
                      "sharedBus.sda = GPIO 17", "weight.DOUT = GPIO 9", "digit.A = GPIO 47"})
        CHECK(has(part));
    scenario("ping\rPING\nPiNg\r\n");
    CHECK(lines == std::vector<std::string>(3, "PONG"));
    scenario("\r\n  \t\r");
    CHECK(lines.empty());
    scenario("MOVE 12\nSERVO\nPINGX\n");
    CHECK(lines == std::vector<std::string>(3, "ERROR unknown command, see HELP"));
    scenario("PING 1\nSYSTEM\nGPIO MAP 1\nSYSTEM INFO NOW\n");
    CHECK(lines == std::vector<std::string>(4, "ERROR invalid arguments, see HELP"));
    scenario("PING" + std::string(Terminal::limit - 4, ' ') + "\r");
    CHECK(lines.size() == 1 && has("PONG"));
    scenario("PING" + std::string(Terminal::limit - 3, ' ') + "PING\r\nping\n");
    CHECK(lines.size() == 2 && has("too long") && lines.back() == "PONG");
    scenario(std::string(5000, 'X') + "PING\n");
    CHECK(lines.size() == 1 && has("too long"));
    scenario(std::string("PING\0PING\n", 10) + "\xffPING\nPING\n");
    CHECK(lines.size() == 3 && lines.front() == "ERROR invalid byte" && lines.back() == "PONG");
    scenario("");
    Terminal terminal(capture, fixture);
    send(terminal, "PI");
    CHECK(terminal.pending() && lines.empty());
    terminal.interrupt();
    CHECK(!terminal.pending());
    send(terminal, "NGPING\nPING\n");
    CHECK(lines.size() == 2 && has("interrupted") && lines.back() == "PONG");
    scenario("");
    describe({"fixture", Availability::confirmed, true, true, Verification::verified}, capture);
    describe({"fixture", Availability::confirmed, true, false, Verification::faulted}, capture);
    CHECK(has("initialized | verified | disabled"));
    CHECK(has("not initialized | faulted | disabled"));
    std::cout << cases << " cases, " << assertions << " assertions, " << failures << " failures\n";
    return failures ? 1 : 0;
}
