#pragma once
#include "physical_controller.hpp"
#include <string>

namespace smartelevator::physical::mock {
struct Config {
    Profile car;
    std::string name;
    Millis period;
    double speed, acceleration;
    std::string elevator;
    double kg_per_g{};
};
Config parseMock(const std::string& json);
Config loadMock(const std::string& path);

struct Plant {
    double mm = 0, grams = 0, speed = 0;
    Motion motion = Motion::rest;
    Door door = Door::closed;
    bool held = true;
};

// Test stimulus for one acquisition interval. Manual contacts and mass persist.
enum class Injection {
    none, manual_open, manual_close, unexpected_open, missing, stale, invalid_range,
    conflict, upper, lower, no_link_progress, emergency, reverse, lost_hold,
    no_frame, protection_loss, encoder_fault, contradictory, stuck_door
};
struct Step {
    Injection injection = Injection::none;
    std::optional<double> grams = std::nullopt;
};

class Devices {
  public:
    explicit Devices(const Config&);
    void apply(const Transition&);
    void advance(Millis elapsed);
    std::optional<Observation> sample(Millis now, Step);
    const Plant& raw() const { return plant_; }

  private:
    Config config_;
    Plant plant_;
    std::optional<Door> pending_;
    Millis heartbeat_ = 0;
    std::optional<Observation> previous_;
};

struct Record {
    Plant raw; // Immediately before applying the controller output.
    Event event;
    Transition transition;
    Injection injection;
    std::optional<Visit> outstanding;
};

class Runner {
  public:
    explicit Runner(const Config&);
    Transition command(const Event&);
    Transition step(Step stimulus = {});
    const Controller& controller() const { return controller_; }
    const Plant& plant() const { return devices_.raw(); }
    Millis now() const { return now_; }
    const std::vector<Record>& records() const { return records_; }
    std::string trace() const;

  private:
    Transition feed(const Event&, Injection);
    Config config_;
    Controller controller_;
    Devices devices_;
    std::vector<Record> records_;
    Millis now_ = 0;
};

// Single scripted visit to the farthest configured endpoint from the start.
std::string demonstrate(const Config&, bool emergency);
} // namespace smartelevator::physical::mock
