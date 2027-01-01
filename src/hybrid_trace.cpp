#include "smartelevator/hybrid_run.hpp"
#include <iomanip>
#include <sstream>

namespace smartelevator::hybrid {
namespace {
const char* faultName(physical::Reason f) {
    switch (f) {
    case physical::Reason::emergency: return "emergency";
    case physical::Reason::link: return "link";
    case physical::Reason::position: return "position";
    case physical::Reason::interruption: return "interruption";
    case physical::Reason::expired: return "expired";
    case physical::Reason::disagreement: return "disagreement";
    case physical::Reason::none: return "none";
    default: return "controller fault";
    }
}
} // namespace
std::string describe(const Report& r, const SimulationConfig& c, const physical::mock::Config& m,
                     AllocationPolicy policy, bool trace) {
    std::ostringstream log;
    log << std::setprecision(17) << "hybrid local "
        << (policy == AllocationPolicy::nearest_source ? "nearest" : "ETD")
        << " building=" << std::quoted(c.building.name) << " seed=" << c.seed
        << " mock=" << m.name << " revision=" << m.car.revision << '\n';
    for (const auto& e : c.building.elevators) {
        std::size_t assignments = 0, completed = 0, unfinished = 0;
        for (const auto& item : r.registry.attempts()) {
            const auto& a = item.second;
            if (a.elevator != e.id) continue;
            ++assignments;
            if (a.stage == AttemptStage::exited || a.stage == AttemptStage::completed) ++completed;
            else if (a.stage != AttemptStage::failed) ++unfinished;
        }
        log << e.id << (e.id == m.elevator ? " mock" : " virtual") << " assignments=" << assignments
            << " destinations=" << completed << " unfinished_assigned=" << unfinished << '\n';
    }
    constexpr const char* events[] = {"create","release","computed","decision","plan","motion","stop",
        "open","pickup","board","destination","exit","pickup_failed","closed","infeasible","incomplete","remote"};
    for (const auto& f : r.journal.records()) {
        if (!trace && f.kind != EventKind::request_released && f.kind != EventKind::response_received) continue;
        log << f.occurred_s << " " << (f.physical_id ? (f.elevator_id == m.elevator ? "mock" : "virtual") : "PC")
            << " " << events[static_cast<unsigned>(f.kind)] << " " << f.attempt_id << " " << f.elevator_id;
        if (f.physical_id) log << " floor=" << f.floor << " seq=" << f.physical_id;
        log << '\n';
    }
    if (trace) {
        constexpr const char* states[] = {"inhibited","ready","starting","moving","stopping","holding",
                                         "opening","service","closing","fault"};
        for (const auto& entry : r.controller) {
            const auto& t = entry.transition;
            log << "mock_ms=" << t.time_ms << " " << states[static_cast<unsigned>(t.after)] << " " << entry.attempt;
            if (t.work) log << " operation=" << t.work->operation << " visit=" << t.work->visit
                            << " plan=" << t.work->revision << " target=" << t.work->floor;
            if (entry.reading) log << " acquired_ms=" << entry.reading->acquired_ms;
            log << '\n';
        }
    }
    std::size_t released = 0;
    for (const auto& trip : r.registry.trips()) {
        const auto& attempts = r.registry.attempts();
        const auto original = attempts.find(trip.original.request_id);
        if (original != attempts.end() && original->second.stage != AttemptStage::pending) ++released;
    }
    log << "unreleased=" << r.evaluation.originals - released
        << " released_unfinished=" << released - r.evaluation.completed << '\n';
    log << "fault=" << faultName(r.fault) << " code=" << static_cast<int>(r.fault)
        << " duplicates=" << r.duplicates << " end_s=" << r.end_s
        << " completed=" << r.evaluation.completed << "/" << r.evaluation.originals
        << " unfinished=" << r.evaluation.originals-r.evaluation.completed;
    if (r.evaluation.total_s) log << " J_s=" << *r.evaluation.total_s;
    log << (r.complete ? " COMPLETE " : " INCOMPLETE ") << r.reason << '\n';
    return log.str();
}
} // namespace smartelevator::hybrid
