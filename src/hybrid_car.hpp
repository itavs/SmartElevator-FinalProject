#pragma once
#include "hybrid_execution.hpp"

namespace smartelevator::hybrid::detail {
const ElevatorSpec& compatible(const SimulationConfig&, const physical::mock::Config&, double weight);

class MockCar : public ExecutionProvider {
  public:
    MockCar(const SimulationConfig&, const physical::mock::Config&, const ElevatorSpec&, Script, Report&);
    double next() const override { return seconds(boundary()); }
    void interrupt(double now) override;
    physical::Context context() const override { return context_; }
    bool canSubmit(double now) const override { return now == seconds(now_); }
    Acknowledgment submit(const physical::Visit&) override;
    Update poll() override;
    ElevatorState observe(double now) const override;
    ElevatorDisplay display(double now, View&) const override;
    bool canBoard(double kg) const override;
    std::uint64_t epoch() const override { return exits_; }
    physical::Millis acquired() const override { return reading().acquired_ms; }

  private:
    const physical::Observation& reading() const {
        const auto& sample = controller_.observation();
        require(sample.has_value(), "Controller observation unavailable");
        return *sample;
    }
    physical::Millis boundary() const;
    physical::Transition feed(const physical::Event&);
    physical::mock::Step stimulus() const;
    void confirm(const physical::Transition&, const physical::mock::Step&, std::vector<RecordedEvent>&);
    RecordedEvent fact(EventKind) const;
    physical::Millis due(double duration) const;
    const Floors& floors_;
    const physical::mock::Config& cfg_;
    const ElevatorSpec& spec_;
    Script script_;
    Report& report_;
    const StopPlan& plan_;
    physical::Controller controller_;
    physical::mock::Devices devices_;
    physical::Context context_;
    physical::Millis now_ = 0, deadline_ = 0;
    physical::Id exits_ = 0;
    std::optional<physical::Visit> work_;
    std::optional<physical::Millis> consumed_;
    std::string onboard_;
    bool entering_ = false;
    Floor resting_;
    std::optional<physical::Observation> last_valid_;
};
} // namespace smartelevator::hybrid::detail
