#include "commands.hpp"
#include "lcd1602.hpp"
#include "bus_settings.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {
using namespace diagnostics;
using Bytes = std::vector<std::uint8_t>;
unsigned cases = 0, checks = 0;
void check(bool ok, int line) {
    ++checks;
    if (!ok) {
        std::cerr << "LCD case " << cases << " failed at line " << line << '\n';
        std::exit(1);
    }
}
#define CHECK(...) check((__VA_ARGS__), __LINE__)

struct Recorder : I2cTransport {
    unsigned starts = 0, stops = 0, adds = 0, removes = 0, probes = 0;
    Result startResult = Result::ok, stopResult = Result::ok, addResult = Result::ok;
    Result removeResult = Result::ok, ack = Result::ok;
    std::size_t failAt = 0;
    std::vector<Bytes> writes;
    std::vector<unsigned> waits;
    Result start() override { ++starts; return startResult; }
    Result stop() override { ++stops; return stopResult; }
    Result add(std::uint8_t, void*& h) override { ++adds; h = this; return addResult; }
    Result remove(void*) override { ++removes; return removeResult; }
    Result probe(std::uint8_t a, int ms) override {
        CHECK(a == 0x27 && ms == 50);
        ++probes;
        return ack;
    }
    Result write(void* h, const std::uint8_t* bytes, std::size_t n, int ms) override {
        CHECK(h == this && ms == 50);
        writes.emplace_back(bytes, bytes + n);
        return writes.size() == failAt ? Result::timeout : Result::ok;
    }
    void delayUs(unsigned us) override { waits.push_back(us); }
};

// Independent decoder for the provisional P0..P7 layout.
void row(const Recorder& r, unsigned offset, int address, std::string expected, bool lit = true) {
    expected.resize(16, ' ');
    for (int i = 0; i <= 16; ++i) {
        const int byte = i ? expected[i - 1] : address;
        for (const int shift : {4, 0}) {
            const unsigned base = (((byte >> shift) & 15) << 4) | (lit ? 8 : 0) | (i ? 1 : 0);
            const auto& w = r.writes.at(offset++);
            CHECK(w.size() == 3 && w[0] == base && w[1] == (base | 4) && w[2] == base);
        }
    }
}
std::string reply;
void capture(const char* line) { reply += line; reply += '\n'; }
struct Rig {
    Recorder r;
    I2cBus bus{r};
    Lcd1602 lcd{bus};
    Terminal terminal{capture, system, &lcd};
    static SystemInfo system() { return {"fixture", "sdk", "ESP32-S3", 2, 2, 160, 0, 0, false, 0, 1, 1, 1, 1, 1}; }
    void command(std::string_view input, std::string_view expected) {
        reply.clear();
        for (char c : input) terminal.receive(c);
        terminal.receive('\r');
        terminal.receive('\n');
        CHECK(reply.find(expected) != std::string::npos);
    }
};
void console() {
    ++cases;
    Rig f;
    auto& r = f.r;
    CHECK(controller == 0 && sda == 17 && scl == 18 && frequencyHz == 100000 && lcdAddress == 39);
    for (auto cmd : {"HELP", "VERSION", "SYSTEM STATUS", "SYSTEM INFO", "MEMORY", "UPTIME",
                     "COMPONENTS", "GPIO MAP", "PING"}) {
        f.command(cmd, "\n");
        CHECK(reply.find("ERROR") == std::string::npos);
    }
    f.command("SYSTEM STATUS", "Motion authorization: DENIED");
    f.command("COMPONENTS", "driver present | not initialized");
    f.command("LCD STATUS", "inactive");
    for (auto cmd : {"LCD TEST", "LCD CLEAR", "LCD BACKLIGHT ON", "LCD LINE2 Test"})
        f.command(cmd, "INIT required");
    f.command("LCD DEINIT", "released");
    CHECK(!r.starts && r.writes.empty());

    ++cases;
    for (auto cmd : {"LCD", "LCD INIT now", "LCD BACKLIGHT", "LCD BACKLIGHT 1", "LCD LINE3 A",
                     "LCD LINE1", "LCD LINE1 ", "LCD LINE2 A\tB", "LCD LINE10 A", "LCD LINE2 12345678901234567"})
        f.command(cmd, "ERROR");
    f.command("LCD LINE1 " + std::string(90,'x') + "LCD INIT", "too long");
    f.command(std::string("LCD LINE1 A\0B", 13), "invalid byte");
    CHECK(!r.starts && r.writes.empty());

    ++cases;
    f.command("lcd probe", "ACK 0x27");
    CHECK(r.starts == 1 && r.adds == 1 && r.probes == 1 && r.writes.empty() && !f.lcd.ready());
    f.command("LCD INIT", "visual verification pending");
    CHECK(f.lcd.ready() && r.starts == 1 && r.adds == 1 && r.writes.size() == 15);
    CHECK(r.writes.front() == Bytes{8});
    unsigned i = 1;
    for (unsigned v : {0x38,0x38,0x38,0x28,0x28,0x88,0x08,0x88,0x08,0x18,0x08,0x68,0x08,0xc8}) {
        const auto& w = r.writes.at(i++);
        CHECK(w.size() == 3 && w[0] == v && w[1] == (v | 4) && w[2] == v);
    }
    CHECK(r.waits == std::vector<unsigned>{50000,5000,200,200,200,100,100,3000,100,100});
    f.command("LCD STATUS", "initialized");
    f.command("COMPONENTS", "driver present | initialized | not verified");
    ++cases;
    r.writes.clear();
    f.command("LCD TEST", "pattern 1");
    f.command("LCD TEST", "pattern 2");
    CHECK(r.writes.size() == 136);
    row(r,0,0x80,"SmartElevator");
    row(r,34,0xc0,"LCD TEST 123456");
    row(r,68,0x80,"1234567890ABCDEF");
    row(r,102,0xc0,"FEDCBA0987654321");

    ++cases;
    r.writes.clear();
    f.command("LCD BACKLIGHT OFF", "OK");
    CHECK(r.writes.front() == Bytes{0});
    f.command("  LcD   LiNe1  aB   Cd ", "OK");
    row(r,1,0x80," aB   Cd ",false);
    f.command("LCD LINE2 ABCDEFGHIJKLMNOP", "OK");
    row(r,35,0xc0,"ABCDEFGHIJKLMNOP",false);
    f.command("LCD LINE2 X", "OK");
    row(r,69,0xc0,"X",false);
    f.command("LCD LINE2 12345678901234567","ERROR");
    CHECK(r.writes.size() == 103);
    f.command("LCD CLEAR", "OK");
    CHECK(r.writes.at(103) == Bytes{0,4,0} && r.writes.at(104) == Bytes{16,20,16});
    CHECK(!f.lcd.light() && r.waits.back() == 3000);
    f.command("LCD BACKLIGHT ON","OK");
    CHECK(r.writes.back() == Bytes{8});

    ++cases;
    f.command("LCD INIT","OK");
    CHECK(r.starts == 1 && r.adds == 1 && r.probes == 3);
    f.command("LCD DEINIT","released");
    CHECK(r.writes.back() == Bytes{0} && r.removes == 1 && r.stops == 1);
    f.command("LCD INIT","OK");
    CHECK(r.starts == 2 && r.adds == 2);
}
void failures() {
    ++cases;
    Rig f;
    auto& r = f.r;
    r.ack = Result::missing;
    f.command("LCD INIT", "no ACK");
    CHECK(!f.lcd.ready() && r.writes.empty());
    r.ack = Result::timeout;
    f.command("LCD PROBE","timeout");
    f.command("LCD STATUS","fault");
    r.ack = Result::ok;
    f.command("LCD PROBE","ACK");
    f.command("LCD TEST","INIT required");

    ++cases;
    r.failAt = 4;
    f.command("LCD INIT","timeout");
    CHECK(r.writes.size() == 4 && !f.lcd.ready());
    f.command("LCD INIT","OK");
    r.failAt = r.writes.size() + 4;
    f.command("LCD LINE1 Partial","timeout");
    f.command("LCD CLEAR","INIT required");
    CHECK(r.writes.size() == r.failAt && f.lcd.fault());
    f.command("LCD INIT","OK");
    CHECK(!f.lcd.fault());
    ++cases;
    r.removeResult = Result::io;
    f.command("LCD DEINIT","cleanup failed");
    CHECK(r.stops == 0 && f.lcd.attached());
    r.removeResult = Result::ok;
    r.stopResult = Result::io;
    f.command("LCD DEINIT","cleanup failed");
    CHECK(!f.lcd.attached());
    r.stopResult = Result::ok;
    f.command("LCD DEINIT","released");
    CHECK(r.stops == 2);
    ++cases;
    r.startResult = Result::io;
    f.command("LCD INIT","setup failed");
    r.startResult = Result::ok;
    r.addResult = Result::io;
    f.command("LCD INIT","setup failed");
    CHECK(!f.lcd.attached() && r.stops == 3);
}
void sharingAndMapping() {
    ++cases;
    Rig f;
    Device peer, duplicate;
    CHECK(f.bus.attach(peer,0x30) == Result::ok);
    CHECK(f.bus.attach(duplicate,0x30) == Result::busy);
    CHECK(f.bus.attach(duplicate,0x80) == Result::invalid);
    CHECK(f.lcd.init() == Result::ok && f.r.starts == 1);
    CHECK(f.lcd.deinit() == Result::ok && f.r.stops == 0);
    CHECK(f.bus.detach(peer) == Result::ok && f.r.stops == 1);
    ++cases;
    Backpack pins;
    pins.rs = 1;
    Lcd1602 invalid(f.bus,pins);
    CHECK(invalid.init() == Result::invalid && f.r.starts == 1);
    pins.rw = 0;
    pins.lightActiveHigh = false;
    pins.data = {7,6,5,4};
    Lcd1602 mapped(f.bus,pins);
    f.r.writes.clear();
    CHECK(mapped.init() == Result::ok);
    CHECK(f.r.writes.at(1) == Bytes{0xc0,0xc4,0xc0});
    CHECK(mapped.line(0,"A") == Result::ok);
    CHECK(f.r.writes.at(17) == Bytes{0x22,0x26,0x22});
    CHECK(mapped.deinit() == Result::ok && f.r.writes.back() == Bytes{8});
}
} // namespace

int main() {
    console();
    failures();
    sharingAndMapping();
    std::cout << cases << " LCD cases, " << checks << " assertions, 0 failures\n";
}
