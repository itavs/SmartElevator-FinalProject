#include "readiness_metrics.hpp"
#include <iostream>
#include <stdexcept>

namespace smartelevator::readiness {
std::int64_t fakeTime{}, delta{};
std::int64_t nowUs() {
    const auto t = fakeTime;
    fakeTime += delta;
    return t;
}
}

using namespace smartelevator;
using namespace smartelevator::execution;
using namespace smartelevator::readiness;

void check(bool value) {
    if (!value) throw std::runtime_error("Readiness metric mismatch");
}

int main() {
    Monitor monitor;
    const auto& m = monitor.metrics();
    check(!m.resources && !m.session.samples);
    fakeTime = 110;
    monitor.woke(100);
    monitor.woke(120);
    monitor.woke(-1);
    check(m.wakeDelay.samples == 2 && m.wakeDelay.maxUs == 10 &&
          m.wakeDelay.lastUs == 0 && m.clockErrors == 1);
    monitor.observeQueue(0, 0);
    monitor.observeQueue(4, 4);
    monitor.observeQueue(2, 4);
    check(m.queueDepth == 2 && m.queueCapacity == 4 && m.queuePeak == 4 && m.queueFullSamples == 1);

    physical::Profile profile{7, {{0,0},{1,40}}, 0, -60, 200, 2, 100, 20, 10, false, true};
    physical::InhibitedAdapter controller(std::move(profile), 1);
    delta = 5;
    auto d = monitor.process(controller, 0, {}, physical::Tick{});
    check(!d.outputsEnabled && d.block == physical::Block::missingDriver &&
          m.controllerBlocks == 1 && m.controllerTrips == 1 && m.controller.lastUs == 5);
    delta = -1;
    monitor.process(controller, 1, {}, physical::Interrupt{});
    check(m.controller.samples == 1 && m.clockErrors == 2 && m.controllerTrips == 2);

    constexpr Binding b{1,2,3,4,5,6};
    using K = Kind;
    using R = execution::Result;
    Session session(b, 10);
    std::uint64_t bytes = 0;
    delta = 7;
    auto send = [&](Sender sender, Message message, R expected = R::applied) {
        const auto packet = encode(message);
        check(packet.has_value());
        bytes += packet->size();
        check(monitor.apply(session, sender, *packet, 1) == expected);
        check(m.frameBytes == bytes && m.historyUsed == session.size());
    };
    send(Sender::pc, {K::hello,b,1});
    delta = 3;
    send(Sender::pc, {K::hello,b,1}, R::duplicate);
    send(Sender::peer, {K::ready,b,1,1,{},0,synthetic_capability});
    check(m.duplicates == 1 && !m.sessionErrors && m.session.samples == 3 &&
          m.session.maxUs == 7 && m.session.lastUs == 3);
    auto busy = session;
    for (Id seq = 2; seq <= history_limit + 1; ++seq) {
        Command c{seq,seq,1,0,100};
        send(Sender::pc, {K::submit,b,seq,0,c});
        check(m.operationOccupied);
        send(Sender::peer, {K::rejected,b,seq,seq,c,0,1});
        check(!m.operationOccupied);
    }
    send(Sender::pc, {K::submit,b,history_limit+2,0,{99,99,1,0,100}}, R::full);
    check(m.historyPeak == m.historyCapacity && m.historyRefusals == 1 && m.sessionErrors == 1);
    session = busy;
    Command first{1,1,1,0,100};
    send(Sender::pc, {K::submit,b,2,0,first});
    send(Sender::pc, {K::query,b,3,0,first});
    check(m.operationOccupied && m.queryOccupied && m.historyPeak == history_limit);
    send(Sender::pc, {K::query,b,4,0,first}, R::busy);
    check(m.busy == 1 && m.sessionErrors == 2 && session.state() == State::failed);
    std::cout << "Deterministic readiness metrics passed\n";
}
