#include "workload.hpp"
#include "allocation_fixture.hpp"
#include <cstdio>
#include <cinttypes>

namespace smartelevator::bench {
using namespace execution;
static_assert(!physical::Decision::outputsEnabled);

void Workload::fail() {
    pc.disconnect();
    peer.disconnect();
    phase = Phase::failed;
}

bool Workload::exchange(bool fromPc, const Message& m, Millis now) {
    auto frame = (fromPc ? pc : peer).send(m,now);
    if (!frame) return false;
    std::string_view bytes(*frame);
    return (fromPc ? peer : pc).receive(bytes,now) == execution::Result::applied && bytes.empty();
}

void Workload::tick(Millis now) {
    if (done()) return;
    if (!pc.poll(now) || !peer.poll(now)) return fail();
    constexpr Command command{1,1,1,0,500};
    using K = Kind;
    switch (phase) {
    case Phase::allocate: {
        auto config = embedded_fixture::configuration();
        AllocationEngine engine(AllocationPolicy::estimated_destination,embedded_fixture::limits);
        if (std::holds_alternative<Error>(engine.initialize(config))) return fail();
        for (const auto& car : config.building.elevators)
            if (std::holds_alternative<Error>(engine.observe({car.id,0,car.initial_floor,{},{},{}})))
                return fail();
        auto response = engine.allocate({"Fixture1",0,0,2});
        auto* choice = std::get_if<Response>(&response);
        if (!choice || choice->request_id != "Fixture1" || choice->elevator_id != "A") return fail();
        allocated = true;
        phase = Phase::hello;
        break;
    }
    case Phase::hello:
        if (!exchange(true,{K::hello,binding,1},now)) return fail();
        phase = Phase::ready;
        break;
    case Phase::ready:
        if (!exchange(false,{K::ready,binding,1,1,{},0,synthetic_capability},now)) return fail();
        phase = Phase::submit;
        break;
    case Phase::submit:
        if (!exchange(true,{K::submit,binding,2,0,command},now)) return fail();
        phase = Phase::acknowledge;
        break;
    case Phase::acknowledge:
        if (!exchange(false,{K::received,binding,2,2,command},now)) return fail();
        phase = Phase::deny;
        break;
    case Phase::deny: {
        const auto* record = peer.session().find(command.operation);
        if (!record || record->stage != Stage::received) return fail();
        const auto& c = record->command;
        physical::Visit visit{{binding.boot,binding.session,binding.profile},
                              c.operation,c.visit,c.revision,c.floor,c.expiry};
        auto d = monitor.process(adapter,now,{},visit);
        denied = d.block == physical::Block::deniedCommand && d.controller.after == physical::State::fault;
        if (!denied || !missing || !exchange(false,{K::rejected,binding,3,record->submission,c,0,1},now))
            return fail();
        phase = Phase::finished;
        return;
    }
    default: return fail();
    }
    auto d = monitor.process(adapter,now,{},physical::Tick{});
    missing = d.block == physical::Block::missingDriver && d.controller.after == physical::State::fault;
    if (!missing) fail();
}

const char* Workload::report(std::string_view command) {
    const auto& m = monitor.metrics();
    const auto& p = pc.metrics();
    const auto& s = peer.metrics();
    if (command == "HELP") return "HELP METRICS SESSION FAULTS";
    if (command == "SESSION") {
        std::snprintf(line,sizeof line,
            "SYNTHETIC session=1 run=%s allocation=%s operation=%s history=%zu/%zu sensors=UNKNOWN motion=DENIED",
            phase == Phase::finished ? "finished" : phase == Phase::failed ? "failed" : "pending",
            allocated ? "Fixture1->A" : "unknown", phase == Phase::finished ? "rejected" : "unconfirmed",
            p.historyUsed,p.historyCapacity);
    } else if (command == "FAULTS") {
        std::snprintf(line,sizeof line,
            "failed=%u missing_driver=%u denied_command=%u blocks=%u trips=%u session_errors=%u clock_errors=%u",
            unsigned(phase == Phase::failed),unsigned(missing),unsigned(denied),unsigned(m.controllerBlocks),
            unsigned(m.controllerTrips),unsigned(p.sessionErrors+s.sessionErrors),
            unsigned(m.clockErrors+p.clockErrors+s.clockErrors));
    } else if (command == "METRICS") {
        if (!m.resources) return "Resources unavailable";
        const auto& r = *m.resources;
        std::snprintf(line,sizeof line,
            "heap_free=%zu heap_min=%zu largest=%zu main_stack_min_free=%zu controller_max_us=%" PRIu64
            " pc_apply_max_us=%" PRIu64 " peer_apply_max_us=%" PRIu64 " wake_max_us=%" PRIu64
            " frames=%u bytes=%" PRIu64,
            r.freeBytes,r.minimumBytes,r.largestBlockBytes,r.stackWatermarkBytes,m.controller.maxUs,
            p.session.maxUs,s.session.maxUs,m.wakeDelay.maxUs,unsigned(p.session.samples),p.frameBytes);
    } else return "ERROR read-only command expected";
    return line;
}
} // namespace smartelevator::bench
