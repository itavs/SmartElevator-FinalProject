#pragma once
#include "gui_snapshot.hpp"
#include "mock_hardware.hpp"

namespace smartelevator::hybrid {
// Value copies for host presentation only. No sensor data enters ElevatorState.
struct RiderView {
    std::string original;
    RequestAttempt attempt;
    bool infeasible;
};
struct View {
    GuiSnapshot fleet{};
    std::string mock_id;
    physical::State state{};
    physical::Reason fault{};
    physical::Action last_action{};
    physical::Millis action_ms{};
    std::optional<physical::Visit> work;
    std::optional<physical::Observation> current, last_valid, rejected;
    bool secured{};
    std::size_t faults{}, exited{};
    std::vector<RiderView> riders;
    std::vector<std::string> heads;
};

struct Observer {
    virtual ~Observer() = default;
    virtual bool wantsFrame(double now) = 0;
    virtual void publish(View frame) = 0;
    // Called only before an existing time advance. False cancels the whole session.
    virtual bool proceed(double next_s) = 0;
};
} // namespace smartelevator::hybrid
