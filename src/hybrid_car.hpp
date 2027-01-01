#pragma once
#include "smartelevator/hybrid_run.hpp"
#include "smartelevator/hybrid_view.hpp"

namespace smartelevator::hybrid::detail {
constexpr physical::Millis horizon = 3600000;
inline double seconds(physical::Millis ms) { return static_cast<double>(ms) / 1000; }
inline Floor target(const ServiceVisit& v) { return v.pickup ? v.request.src : v.request.dst; }
inline void require(bool ok, const char* why) {
    if (!ok) throw Error{ErrorCode::conflict, why};
}
template<class T> T take(std::variant<T, Error> result) {
    if (auto* err = std::get_if<Error>(&result)) throw *err;
    return std::get<T>(std::move(result));
}

const ElevatorSpec& compatible(const SimulationConfig&, const physical::mock::Config&, double weight);

class MockCar {
  public:
    MockCar(const SimulationConfig&, const physical::mock::Config&, const ElevatorSpec&, Script, Report&);
    double next() const { return seconds(boundary()); }
    void interrupt(double now);
    void startHead(double now);
    std::vector<RecordedEvent> tick();
    ElevatorState observe(double now) const;
    ElevatorDisplay display(double now, View&) const;
    bool canBoard(double kg) const;
    std::uint64_t epoch() const { return exits_; }
    physical::Millis acquired() const { return reading().acquired_ms; }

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
    StopPlan& plan_;
    physical::Controller controller_;
    physical::mock::Devices devices_;
    physical::Context context_;
    physical::Millis now_ = 0, deadline_ = 0;
    physical::Id serial_ = 0, exits_ = 0;
    std::optional<physical::Visit> work_;
    std::optional<physical::Millis> consumed_;
    std::string onboard_;
    bool entering_ = false;
    Floor resting_;
    std::optional<physical::Observation> last_valid_;
};
} // namespace smartelevator::hybrid::detail
