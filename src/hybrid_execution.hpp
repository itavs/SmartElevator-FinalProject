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

// Internal PC boundary. A receipt carries no service events. Submission can
// return immediately at any of these stages, including before receipt.
enum class Receipt { submitted, received, accepted };
struct Acknowledgment {
    physical::Visit visit;
    Receipt stage;
};
struct Evidence {
    physical::Visit visit;
    std::vector<RecordedEvent> facts;
};
struct Pending {};
using Update = std::variant<Pending, Acknowledgment, Evidence, Error>;

inline bool correlated(const physical::Visit& a, const physical::Visit& b) {
    return a.operation == b.operation && a.visit == b.visit && a.revision == b.revision &&
           a.context.boot == b.context.boot && a.context.session == b.context.session &&
           a.context.profile == b.context.profile && a.floor == b.floor && a.expires_ms == b.expires_ms;
}

// The denied TCP bench can exchange visits but cannot supply car observations.
struct VisitPort {
    virtual ~VisitPort() = default;
    virtual physical::Context context() const = 0;
    virtual Acknowledgment submit(const physical::Visit&) = 0;
    virtual Update poll() = 0;
    virtual void interrupt(double now) = 0;
};

struct ExecutionProvider : VisitPort {
    virtual double next() const = 0; // Next PC knowledge boundary, even while idle.
    virtual bool canSubmit(double now) const = 0;
    virtual physical::Millis acquired() const = 0;
    virtual ElevatorState observe(double now) const = 0;
    virtual ElevatorDisplay display(double now, View&) const = 0;
    virtual bool canBoard(double kg) const = 0;
    virtual std::uint64_t epoch() const = 0;
};

// One provider per run, bound to the report's initially empty execution plan.
// Inputs are validated by the composition root. Errors follow the host Error convention.
void validateHybrid(SimulationConfig&);
void execute(const SimulationConfig&, const std::vector<Request>&, AllocationPolicy,
             double weight, Observer*, ExecutionProvider&, Report&);
} // namespace smartelevator::hybrid::detail
