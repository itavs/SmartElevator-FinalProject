#include "hybrid_car.hpp"
#include "smartelevator/config.hpp"
#include <iostream>
#include <stdexcept>

using namespace smartelevator;
using namespace smartelevator::hybrid;
using namespace smartelevator::hybrid::detail;

namespace {
using K = EventKind;
using Visit = physical::Visit;
enum class Mode { delayed, ackOnly, fail, badAck, badVisit, earlyFact, noDoor, duplicate };
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

// Use the existing synthetic controller for all observations. Delay delivery,
// never the original timestamps. The fixture uses a single passenger.
struct Scripted final : MockCar {
    using MockCar::MockCar;
    Mode mode = Mode::delayed;
    unsigned submits = 0, polls = 0;
    bool interrupted = false;
    std::optional<Visit> waiting;
    std::optional<Evidence> held;

    Acknowledgment submit(const Visit& v) override {
        ++submits;
        if (mode != Mode::delayed && mode != Mode::ackOnly && mode != Mode::badAck) {
            auto ack = MockCar::submit(v);
            if (mode == Mode::earlyFact) ack.stage = Receipt::received;
            return ack;
        }
        waiting = v;
        polls = 0;
        return {v, Receipt::submitted};
    }

    Update poll() override {
        auto update = MockCar::poll();
        if (waiting) {
            check(std::holds_alternative<Pending>(update), "Unexpected synthetic service");
            if (++polls == 1) {
                auto copy = *waiting;
                if (mode == Mode::badAck) ++copy.context.boot;
                return Acknowledgment{copy, Receipt::received};
            }
            if (polls == 2) return Pending{};
            if (mode == Mode::ackOnly) return Acknowledgment{*waiting, Receipt::accepted};
            const auto visit = *waiting;
            waiting.reset();
            return MockCar::submit(visit);
        }
        if (held) {
            check(std::holds_alternative<Pending>(update), "Unexpected overlapping evidence");
            auto batch = std::move(*held);
            held.reset();
            return batch;
        }
        if (mode == Mode::fail) return Error{ErrorCode::io, "Injected execution failure"};
        auto* batch = std::get_if<Evidence>(&update);
        if (!batch) return update;
        if (mode == Mode::badVisit) ++batch->visit.visit;
        if (batch->facts.back().kind == K::destination_complete) {
            if (mode == Mode::noDoor) batch->facts.erase(batch->facts.begin());
            if (mode == Mode::duplicate) held = *batch;
            if (mode == Mode::delayed) {
                held = *batch;
                return Pending{};
            }
        }
        return update;
    }

    void interrupt(double now) override {
        interrupted = true;
        MockCar::interrupt(now);
    }
};

struct Cancel final : Observer {
    bool wantsFrame(double) override { return false; }
    void publish(View) override {}
    bool proceed(double next) override { return next < 0.06; }
};

void exercise(const SimulationConfig& cfg, const physical::mock::Config& profile,
              Mode mode, AllocationPolicy policy) {
    Report r;
    Scripted provider(cfg, profile, compatible(cfg, profile, 70), Script::normal, r);
    provider.mode = mode;
    Cancel cancel;
    execute(cfg, {{"A",0,0,2}}, policy, 70, mode == Mode::ackOnly ? &cancel : nullptr, provider, r);
    const auto& trip = r.registry.trips().front();
    if (mode == Mode::delayed || mode == Mode::duplicate) {
        check(r.complete && r.evaluation.total_s && trip.exit_s && provider.submits == 2,
              "Expected exactly two successful visits");
        int destinations = 0;
        for (const auto& f : r.journal.records()) {
            if (f.kind != K::destination_complete) continue;
            ++destinations;
            check(*r.evaluation.total_s == f.occurred_s, "Objective used receipt time");
            if (mode == Mode::delayed) {
                check(f.observed_s > f.occurred_s, "Missing delivery delay");
                auto before = take(Evaluator::evaluate(r.registry, r.journal, f.occurred_s));
                auto after = take(Evaluator::evaluate(r.registry, r.journal, f.observed_s));
                check(!before.completed && !before.total_s && after.completed == 1,
                      "Cutoff includes unseen completion");
            }
        }
        check(destinations == 1 && r.duplicates == (mode == Mode::duplicate ? 2u : 0u),
              "Repeated service credit");
        return;
    }
    check(provider.interrupted && !r.complete && !r.evaluation.total_s && !trip.destination_s &&
          !trip.exit_s && r.fault == physical::Reason::interruption && !r.mock_plan.work.empty(),
          "Invalid work was not inhibited");
    if (mode == Mode::ackOnly) {
        check(provider.polls >= 3 && provider.submits == 1 && r.reason == "Stopped by operator",
              "Pending work lost or resubmitted");
        for (const auto& event : r.journal.records()) check(!event.physical_id, "ACK became a fact");
    }
    if (mode == Mode::fail) check(r.reason == "Injected execution failure", "Fault not propagated");
    if (mode == Mode::noDoor) check(r.reason == "Missing opening evidence", "Opening not required");
    if (mode == Mode::badAck) check(r.reason == "Mismatched or regressing execution acknowledgment", "Bad ACK");
    if (mode == Mode::badVisit || mode == Mode::earlyFact)
        check(r.reason == "Uncorrelated execution evidence", "Invalid correlation");
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3) return 1;
    const auto cfg = take(loadConfig(argv[1]));
    const auto profile = physical::mock::loadMock(argv[2]);
    for (auto policy : {AllocationPolicy::estimated_destination, AllocationPolicy::nearest_source})
        for (auto mode : {Mode::delayed, Mode::ackOnly, Mode::fail, Mode::badAck, Mode::badVisit,
                          Mode::earlyFact, Mode::noDoor, Mode::duplicate})
            exercise(cfg, profile, mode, policy);
    std::cout << "16 execution boundary cases passed\n";
    return 0;
} catch (const Error& e) {
    std::cerr << e.message << '\n';
    return 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
