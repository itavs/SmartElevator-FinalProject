#pragma once
#include "hybrid_car.hpp"
#include "smartelevator/execution_session.hpp"

namespace smartelevator::hybrid::detail {
namespace wire = smartelevator::execution;

enum class Delivery { normal, duplicate, lost_ack, delayed_open, lost_open, conflict, disconnect, restart,
                      delayed_exit, delayed_close, lost_exit, lost_close, restart_close, disconnect_exit };

// In-process synthetic provider. MockCar remains the sole source of synthetic facts.
class SyntheticExecution final : public MockCar {
public:
    SyntheticExecution(const SimulationConfig&, const physical::mock::Config&, Script, Report&, Delivery);
    Acknowledgment submit(const physical::Visit&) override;
    Update poll() override;
    ElevatorDisplay display(double now, View&) const override;
    void interrupt(double now) override;
    const wire::Session& ledger() const { return pc_; }
    unsigned dispatches() const { return dispatches_; }
    unsigned duplicates() const { return duplicates_; }

private:
    using Id = physical::Id;
    using Time = physical::Millis;
    wire::Binding binding_;
    wire::Session pc_, peer_;
    const StopPlan& planRef_;
    Delivery delivery_;
    Time now_{};
    Id tx_{}, rx_{}, submission_{};
    unsigned dispatches_{}, duplicates_{};
    wire::Command command_{};
    std::optional<physical::Visit> visit_;
    struct Deferred {
        wire::Kind kind;
        Evidence batch;
        std::string frame;
    };
    std::optional<Deferred> deferred_;

    Id send(wire::Kind, wire::Command = {});
    std::string emitFrame(wire::Kind, Id reply, wire::Command = {}, Id value = 0, Time occurred = 0);
    void receive(const std::string&);
    void deliver(wire::Kind, const std::string&);
    Update tick();
};
} // namespace smartelevator::hybrid::detail
