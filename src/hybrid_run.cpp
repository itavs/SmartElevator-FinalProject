#include "hybrid_car.hpp"
#include "smartelevator/allocation_endpoint.hpp"
#include "smartelevator/scenario_source.hpp"

namespace smartelevator::hybrid {
namespace {
using namespace detail;
constexpr std::size_t attempts = 256;

struct Session {
    const SimulationConfig& cfg;
    const std::vector<Request>& originals;
    RunSettings settings;
    AllocationEndpoint& endpoint;
    Report& out;
    ExecutionProvider& provider;
    physical::Id operation = 0;
    std::optional<physical::Visit> active;
    Receipt receipt = Receipt::submitted;
    double submitted = 0;
    // Only the current visit, at most one witness per physical phase.
    std::map<EventKind, std::pair<double, Floor>> seen;
    double lastOccurrence = 0;
    SimulationEngine engine;
    ScenarioSource source{attempts};
    std::set<std::string> reserved;
    using Token = std::pair<std::string, std::uint64_t>;
    std::map<std::size_t, std::string> pending;
    std::map<std::size_t, std::set<Token>> spent;
    std::uint64_t serial = 0, physical_id = 0;

    Session(const SimulationConfig& c, const std::vector<Request>& rows, AllocationEndpoint& ep,
            ExecutionProvider& execution, Report& report, double weight)
        : cfg(c), originals(rows), settings{weight, 16384, attempts, attempts*2, seconds(horizon)},
          endpoint(ep), out(report), provider(execution) {
        take(source.load(rows, cfg));
        auto virtuals = cfg;
        auto& cars = virtuals.building.elevators;
        cars.erase(std::remove_if(cars.begin(), cars.end(), [&](const auto& e){return e.id == out.mock_plan.elevator_id;}),
                   cars.end());
        take(engine.initialize(virtuals, settings));
        take(out.registry.initialize(source.originalCohort(), cfg, settings));
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const auto& r = rows[i];
            require(r.time_ms < horizon && r.request_id.size() <= 256, "Hybrid input limit exceeded");
            reserved.insert(r.request_id);
            bool feasible = false;
            for (const auto& e : cfg.building.elevators) {
                if (!e.floors.contains(r.src) || !e.floors.contains(r.dst)) continue;
                feasible |= weight <= e.max_weight_kg;
                const double service = take(serviceDuration(out.registry.trips()[i].latent, e.boarding_time_s));
                require(service <= settings.max_time_s && (service == 0 ||
                    service + settings.max_time_s > settings.max_time_s), "Unsupported service duration");
            }
            if (!feasible) out.registry.markInfeasible(i);
        }
        take(endpoint.configure(cfg, {}));
        require(endpoint.ready(), "Local endpoint not ready");
        capture({}, false);
    }

    void capture(const std::string& id, bool post) {
        Capture batch{id, post, provider.acquired(), {}};
        for (const auto& e : cfg.building.elevators)
            batch.states.push_back(e.id == out.mock_plan.elevator_id ? provider.observe(engine.now()) :
                                   take(engine.observe(e.id)));
        take(endpoint.observations(batch.states));
        out.captures.push_back(std::move(batch));
    }

    void record(EventKind kind, std::size_t i, const std::string& id, const std::string& car = {}) {
        take(out.journal.record({kind,engine.now(),engine.now(),0,i,id,car,originals[i].src}));
    }

    void create(const OnlineRequest& r, std::size_t i) {
        take(out.registry.addAttempt(r, i, attempts));
        record(EventKind::request_created, i, r.request_id);
    }

    void allocate(const OnlineRequest& r, std::size_t i) {
        record(EventKind::request_released, i, r.request_id);
        take(out.registry.release(r.request_id));
        const auto& trip = out.registry.trips()[i];
        if (trip.infeasible) return record(EventKind::infeasible_trip, i, r.request_id);
        capture(r.request_id, false);
        take(endpoint.submit(r));
        auto reply = take(endpoint.sample()).completion;
        require(reply && reply->kind == EndpointKind::response && reply->response &&
                reply->response->request_id == r.request_id, "Missing or mismatched allocation");
        const auto& car = reply->response->elevator_id;
        const auto& cars = cfg.building.elevators;
        const auto it = std::find_if(cars.begin(), cars.end(), [&](const auto& e){ return e.id == car; });
        require(it != cars.end() && it->floors.contains(r.src) && it->floors.contains(r.dst),
                "Invalid response elevator");
        record(EventKind::allocation_computed, i, r.request_id);
        record(EventKind::response_received, i, r.request_id, car);
        take(out.registry.assign(*reply->response));
        const auto service = take(serviceDuration(trip.latent, it->boarding_time_s));
        const bool synthetic = car == out.mock_plan.elevator_id;
        auto plan = take(ServiceScheduler::append(synthetic ? out.mock_plan : take(engine.plan(car)),
                                                  i, r, trip.weight_kg, service));
        if (synthetic) {
            ++plan.revision;
            out.mock_plan = std::move(plan);
        } else take(engine.accept(plan));
        record(EventKind::plan_accepted, i, r.request_id, car);
        capture(r.request_id, true);
    }

    void apply(RecordedEvent fact) {
        fact.physical_id = ++physical_id; // One evidence sequence across both execution paths.
        take(out.journal.record(fact));
        take(out.registry.apply(fact));
        if (fact.kind != EventKind::pickup_failed) return;
        const auto i = *fact.trip;
        std::string id;
        do { id = "Retry" + std::to_string(++serial); } while (!reserved.insert(id).second);
        create({id,engine.now(),originals[i].src,originals[i].dst}, i);
        pending.emplace(i, id);
    }

    bool retry() {
        for (auto it = pending.begin(); it != pending.end(); ++it) {
            const auto i = it->first;
            const auto& r = out.registry.attempts().at(it->second).request;
            bool fresh = false;
            for (const auto& e : cfg.building.elevators) {
                if (!e.floors.contains(r.src) || !e.floors.contains(r.dst)) continue;
                const bool synthetic = e.id == out.mock_plan.elevator_id;
                const auto kg = settings.passenger_weight_kg;
                if (synthetic ? provider.canBoard(kg) : engine.canBoard(e.id, kg))
                    fresh |= spent[i].emplace(e.id, synthetic ? provider.epoch() : engine.capacityEpoch(e.id)).second;
            }
            if (fresh) {
                pending.erase(it);
                allocate(r, i);
                return true;
            }
        }
        return false;
    }

    View snapshot(bool terminal) const {
        View v;
        auto& g = v.fleet;
        g.virtual_time_s = engine.now();
        g.terminal = terminal;
        g.status = !terminal ? "Running" : out.complete ? "Completed" : "Incomplete";
        g.reason = out.reason;
        g.building_name = cfg.building.name;
        const auto& floors = cfg.building.floors;
        g.min_floor = floors.at(0);
        g.max_floor = floors.at(floors.size()-1);
        const auto count = std::min<std::uint64_t>(32, floors.size());
        for (std::uint64_t i = 0; i < count; ++i)
            g.floor_labels.push_back(floors.at(count == 1 ? 0 : i*(floors.size()-1)/(count-1)));
        for (const auto& e : cfg.building.elevators) {
            const bool synthetic = e.id == out.mock_plan.elevator_id;
            g.elevators.push_back(synthetic ? provider.display(engine.now(), v) : take(engine.display(e.id, attempts*2)));
            const auto& plan = synthetic ? out.mock_plan : take(engine.plan(e.id));
            v.heads.push_back(plan.work.empty() ? "" : plan.work.front().request.request_id +
                              (plan.work.front().pickup ? " pickup" : " destination"));
        }
        g.evaluation = terminal ? out.evaluation :
            take(Evaluator::evaluate(out.registry, out.journal, engine.now(), false));
        g.released_originals = source.releasedCount();
        g.attempts = out.registry.attempts().size();
        for (const auto& trip : out.registry.trips()) if (trip.exit_s) ++v.exited;
        const auto& records = out.journal.records();
        g.journal_size = records.size();
        for (const auto& f : records) {
            if (f.kind != EventKind::request_created) continue;
            const auto& a = out.registry.attempts().at(f.attempt_id);
            const auto& trip = out.registry.trips()[a.trip];
            v.riders.push_back({trip.original.request_id,a,trip.infeasible});
        }
        for (auto i = records.rbegin(); i != records.rend(); ++i) {
            if (i->kind != EventKind::response_received) continue;
            const auto& r = out.registry.attempts().at(i->attempt_id).request;
            g.last_assignment = DisplayAssignment{r.request_id,i->elevator_id,r.src,r.dst};
            break;
        }
        return v;
    }

    void acknowledge(const Acknowledgment& ack) {
        require(active && correlated(*active, ack.visit) && ack.stage >= receipt,
                "Mismatched or regressing execution acknowledgment");
        receipt = ack.stage;
    }

    void submitHead(double now) {
        const auto& plan = out.mock_plan;
        if (active || plan.work.empty() || !provider.canSubmit(now)) return;
        ++operation;
        active = physical::Visit{provider.context(), operation, operation, plan.revision,
                                 target(plan.work.front()), horizon};
        lastOccurrence = submitted = now;
        receipt = Receipt::submitted;
        seen.clear();
        acknowledge(provider.submit(*active));
    }

    void consume(Update& update, double now) {
        if (active) require(now < seconds(active->expires_ms), "Expired execution visit");
        if (auto* ack = std::get_if<Acknowledgment>(&update)) return acknowledge(*ack);
        auto* batch = std::get_if<Evidence>(&update);
        if (!batch) return; // Pending, possibly with a refreshed observation.
        auto& plan = out.mock_plan;
        require(active && receipt == Receipt::accepted && correlated(*active, batch->visit) &&
                !plan.work.empty() && !batch->facts.empty(), "Uncorrelated execution evidence");
        for (auto& f : batch->facts) {
            require(active.has_value(), "Evidence after visit closure");
            const auto& head = plan.work.front();
            using K = EventKind;
            require(f.kind >= K::motion_started && f.kind <= K::doors_closed &&
                    f.trip == head.trip && f.attempt_id == head.request.request_id &&
                    f.elevator_id == plan.elevator_id && (f.kind == K::motion_started || f.floor == active->floor) &&
                    f.occurred_s >= submitted && f.occurred_s <= now, "Invalid visit fact");
            const auto witness = std::make_pair(f.occurred_s, f.floor);
            if (const auto prior = seen.find(f.kind); prior != seen.end()) {
                require(prior->second == witness, "Conflicting visit fact");
                ++out.duplicates;
                continue;
            }
            require(f.occurred_s >= lastOccurrence, "Regressing visit evidence");
            if (f.kind == K::motion_started) require(seen.empty(), "Late motion evidence");
            if (f.kind == K::pickup || f.kind == K::pickup_failed || f.kind == K::boarding_complete)
                require(head.pickup, "Unexpected pickup evidence");
            if (f.kind == K::destination_complete || f.kind == K::physical_exit)
                require(!head.pickup, "Unexpected destination evidence");
            seen.emplace(f.kind, witness);
            lastOccurrence = f.occurred_s;
            // Stop and door witnesses must precede any service credit. The
            // registry remains the sole owner of passenger stage transitions.
            if (f.kind != K::motion_started && f.kind != K::actual_stop)
                require(seen.count(K::actual_stop), "Missing stop evidence");
            if (f.kind >= K::pickup)
                require(seen.count(K::doors_open), "Missing opening evidence");
            if (f.kind == K::doors_closed)
                require(seen.count(head.pickup ? K::boarding_complete : K::physical_exit) ||
                        seen.count(K::pickup_failed), "Missing transfer evidence");
            f.observed_s = now;
            apply(f);
            if (f.kind == K::pickup_failed) {
                require(head.pickup && plan.work.size() >= 2 && !plan.work[1].pickup &&
                        plan.work[1].request.request_id == head.request.request_id, "Missing paired destination");
                plan.work.erase(plan.work.begin()+1);
                ++plan.revision;
            } else if (f.kind == K::doors_closed) {
                plan.work.erase(plan.work.begin());
                ++plan.revision;
                active.reset();
            }
        }
    }

    void execute(Observer* observer) {
        for (;;) {
            const double now = engine.now();
            // Watchdogs inhibit first. Commit simultaneous physical evidence in source order.
            Update update = Pending{};
            if (now == provider.next()) update = provider.poll();
            if (auto* error = std::get_if<Error>(&update)) throw *error;
            while (engine.nextEventTime() == now) apply(take(engine.step()));
            consume(update, now);
            require(now < seconds(horizon), "Hybrid clock limit reached");
            submitHead(now);
            const auto i = source.releasedCount();
            const double release = i < originals.size() ? seconds(originals[i].time_ms) : seconds(horizon);
            if (release == now) {
                auto r = take(source.releaseNext(originals[i].time_ms));
                require(r.has_value(), "Missing original release");
                create(*r, i);
                allocate(*r, i);
                continue;
            }
            if (retry()) continue;
            const auto next = engine.nextEventTime();
            if (!next && out.mock_plan.work.empty() && i == originals.size()) break;
            const auto wake = provider.next();
            const auto boundary = std::min({next.value_or(seconds(horizon)), wake, release});
            require(boundary > now && wake > now, "Execution clock failed to advance");
            if (observer) {
                if (observer->wantsFrame(now)) observer->publish(snapshot(false));
                require(observer->proceed(boundary), "Stopped by operator");
            }
            take(engine.advanceTo(boundary));
        }
        take(endpoint.close());
        const auto& trips = out.registry.trips();
        out.complete = std::all_of(trips.begin(), trips.end(), [](const auto& t){return t.exit_s.has_value();});
        out.reason = out.complete ? "All passengers exited" : "No further eligible progress";
    }
};
} // namespace

void detail::execute(const SimulationConfig& cfg, const std::vector<Request>& rows,
                     AllocationPolicy policy, double weight, Observer* observer,
                     ExecutionProvider& provider, Report& report) {
    LocalEndpoint endpoint(policy, CoreLimits{3, attempts*2, attempts, 16*1024*1024, 1000000});
    Session session(cfg, rows, endpoint, provider, report, weight);
    try {
        session.execute(observer);
    } catch (const Error& err) {
        provider.interrupt(session.engine.now());
        endpoint.stop();
        report.reason = err.message;
    }
    const auto now = report.end_s = session.engine.now();
    if (!report.complete)
        take(report.journal.record({EventKind::run_incomplete,now,now,0,std::nullopt,"","",0}));
    report.evaluation = take(Evaluator::evaluate(report.registry, report.journal, now, report.complete));
    if (observer) observer->publish(session.snapshot(true));
}

void detail::validateHybrid(SimulationConfig& cfg) {
    auto sort = [](Floors& f){ if (!f.range) std::sort(f.values.begin(), f.values.end()); };
    sort(cfg.building.floors);
    for (auto& e : cfg.building.elevators) {
        sort(e.floors);
        require(e.id.size() <= 256, "Hybrid elevator ID exceeds 256 bytes");
    }
    take(validateConfiguration(cfg));
}

Result<Report> run(SimulationConfig cfg, const physical::mock::Config& m, const std::vector<Request>& rows,
                   AllocationPolicy policy, Script script, double weight, Observer* observer) {
    try {
        detail::validateHybrid(cfg);
        Report report;
        MockCar mock(cfg, m, compatible(cfg,m,weight), script, report);
        detail::execute(cfg, rows, policy, weight, observer, mock, report);
        return Result<Report>{std::move(report)};
    } catch (const Error& err) {
        return err;
    } catch (const std::bad_alloc&) {
        return Error{ErrorCode::resource_limit, "Hybrid storage unavailable"};
    }
}
} // namespace smartelevator::hybrid
