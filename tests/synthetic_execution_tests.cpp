#include "synthetic_execution.hpp"
#include "smartelevator/config.hpp"
#include "smartelevator/request_csv.hpp"
#include <iostream>
#include <stdexcept>

using namespace smartelevator;
using namespace smartelevator::hybrid;
using namespace smartelevator::hybrid::detail;
namespace {
struct Cancel final : Observer {
    bool wantsFrame(double) override { return false; }
    void publish(View) override {}
    bool proceed(double next) override { return next < 0.06; }
};

void exercise(const SimulationConfig& cfg, const physical::mock::Config& profile,
              const std::vector<Request>& rows, AllocationPolicy policy) {
    for (auto script : {Script::normal, Script::emergency}) {
        const auto base = take(run(cfg, profile, rows, policy, script));
        const auto trace = describe(base, cfg, profile, policy, true);
        for (auto delivery : {Delivery::normal, Delivery::duplicate, Delivery::lost_ack}) {
            Report report;
            SyntheticExecution adapter(cfg, profile, script, report, delivery);
            execute(cfg, rows, policy, 70, nullptr, adapter, report);
            require(trace == describe(report, cfg, profile, policy, true), "Trace changed");
            require(report.evaluation.total_s == base.evaluation.total_s, "Score changed");
            require(adapter.dispatches() == (script == Script::normal ? 4u : 2u), "Unexpected dispatch count");
            require(adapter.ledger().size() == adapter.dispatches(), "Ledger mismatch");
            require((adapter.duplicates() > 0) == (delivery == Delivery::duplicate), "Replay mismatch");
            if (script == Script::normal)
                require(report.complete && adapter.ledger().state() == wire::State::ready, "Incomplete run");
            else require(!report.complete && adapter.ledger().state() == wire::State::failed, "Fault masked");
        }
    }
    const std::vector<Request> one{{"A",0,0,2}};
    for (auto delivery : {Delivery::delayed_exit, Delivery::delayed_close, Delivery::lost_exit,
                          Delivery::disconnect_exit, Delivery::lost_close, Delivery::restart_close}) {
        Report report;
        SyntheticExecution adapter(cfg, profile, Script::normal, report, delivery);
        execute(cfg, one, policy, 70, nullptr, adapter, report);
        const auto* pickup = adapter.ledger().find(1);
        const auto* dest = adapter.ledger().find(2);
        require(pickup && pickup->transfer && pickup->transfer->value == 1 && pickup->closure &&
                pickup->stage == wire::Stage::completed, "Missing boarding or closure");
        require(dest && dest->opening && adapter.dispatches() == 2, "Visit replay or missing opening");
        const bool delayed = delivery == Delivery::delayed_exit || delivery == Delivery::delayed_close;
        const bool exited = delivery != Delivery::lost_exit && delivery != Delivery::disconnect_exit;
        const auto& trip = report.registry.trips().front();
        require(trip.destination_s && trip.exit_s.has_value() == exited &&
                dest->transfer.has_value() == exited && dest->closure.has_value() == delayed,
                "Unsupported passenger transition");
        unsigned credits = 0, exits = 0, closures = 0;
        for (const auto& f : report.journal.records()) {
            if (f.kind == EventKind::destination_complete) ++credits;
            if (f.kind == EventKind::physical_exit) ++exits;
            if (f.kind == EventKind::doors_closed) ++closures;
            if (delayed && f.floor == 2 &&
                (f.kind == EventKind::physical_exit || f.kind == EventKind::doors_closed)) {
                const auto& sample = f.kind == EventKind::physical_exit ? dest->transfer : dest->closure;
                require(sample && f.occurred_s == seconds(sample->occurred) &&
                        f.observed_s == seconds(sample->received), "Transfer timestamp mismatch");
            }
        }
        require(credits == 1 && exits == unsigned(exited) && closures == 1u + unsigned(delayed),
                "Duplicate or missing service facts");
        if (delayed) {
            const auto& sample = delivery == Delivery::delayed_exit ? dest->transfer : dest->closure;
            require(report.complete && report.evaluation.total_s == trip.destination_s &&
                    sample->received > sample->occurred && dest->stage == wire::Stage::completed,
                    "Delay changed score");
        } else {
            require(!report.complete && !report.evaluation.total_s && !report.mock_plan.work.empty() &&
                    adapter.ledger().state() == wire::State::failed && dest->stage == wire::Stage::accepted,
                    "Interrupted visit was discarded or credited");
        }
    }
    for (auto delivery : {Delivery::delayed_open, Delivery::lost_open, Delivery::conflict,
                          Delivery::restart, Delivery::disconnect, Delivery::normal}) {
        Report report;
        SyntheticExecution adapter(cfg, profile, Script::normal, report, delivery);
        Cancel cancel;
        const bool cancelled = delivery == Delivery::normal;
        execute(cfg, one, policy, 70, cancelled ? &cancel : nullptr, adapter, report);
        unsigned credits = 0;
        for (const auto& f : report.journal.records()) {
            if (f.kind != EventKind::destination_complete) continue;
            ++credits;
            const auto* op = adapter.ledger().find(2);
            require(op && op->opening && seconds(op->opening->occurred) == f.occurred_s &&
                    seconds(op->opening->received) == f.observed_s && f.observed_s > f.occurred_s,
                    "Delivery time mismatch");
            require(!take(Evaluator::evaluate(report.registry, report.journal, f.occurred_s)).completed,
                    "Credit before delivery");
            require(report.evaluation.total_s == f.occurred_s, "Receipt changed objective");
        }
        if (delivery == Delivery::delayed_open) {
            require(report.complete && credits == 1 && report.registry.trips().front().exit_s,
                    "Delayed trip failed");
        } else {
            require(!credits && !report.complete && !report.evaluation.total_s &&
                    !report.registry.trips().front().destination_s &&
                    !report.registry.trips().front().exit_s, "Unsupported credit");
            require(adapter.dispatches() == (cancelled ? 1u : 2u), "Automatic recovery");
            if (cancelled) {
                require(adapter.ledger().state() == wire::State::inhibited &&
                        adapter.ledger().find(1)->stage == wire::Stage::cancelled, "Cancellation failed");
            } else require(adapter.ledger().state() == wire::State::failed &&
                           adapter.ledger().find(2)->arrival && !adapter.ledger().find(2)->opening,
                           "Expected fault at destination");
        }
    }
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 4) return 1;
    const auto cfg = take(loadConfig(argv[1]));
    const auto profile = physical::mock::loadMock(argv[2]);
    const auto rows = take(loadRequestCsv(argv[3], cfg, 256, 256));
    for (auto policy : {AllocationPolicy::estimated_destination, AllocationPolicy::nearest_source})
        exercise(cfg, profile, rows, policy);
    std::cout << "36 synthetic provider cases passed\n";
} catch (const Error& e) {
    std::cerr << e.message << '\n';
    return 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
