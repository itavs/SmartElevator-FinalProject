#pragma once
#include "allocation_engine.hpp"
#include "evidence.hpp"
#include "mock_hardware.hpp"
#include "simulation_engine.hpp"

namespace smartelevator::hybrid {
struct Observer;
enum class Script { normal, duplicate, missing, stale, link_loss, emergency, missing_exit, contradictory, invalid_position };

struct Capture {
    std::string attempt;
    bool post_plan;
    physical::Millis acquired_ms;
    std::vector<ElevatorState> states;
};

struct Confirmation {
    physical::Transition transition;
    std::string attempt;
    std::optional<physical::Observation> reading;
};

struct Report {
    TripRegistry registry;
    EventJournal journal{16384};
    Evaluation evaluation;
    std::vector<Capture> captures;
    std::vector<Confirmation> controller;
    StopPlan mock_plan;
    std::size_t duplicates = 0;
    physical::Reason fault = physical::Reason::none;
    double end_s = 0;
    bool complete = false;
    std::string reason;
};

// Accept validated host and mock loader values. No transport or hardware activation.
Result<Report> run(SimulationConfig building, const physical::mock::Config& profile,
                   const std::vector<Request>& originals, AllocationPolicy policy,
                   Script script = Script::normal, double weight_kg = 70,
                   Observer* observer = nullptr);
std::string describe(const Report&, const SimulationConfig&, const physical::mock::Config&,
                     AllocationPolicy, bool trace);
} // namespace smartelevator::hybrid
