#include "smartelevator/execution_session.hpp"
#include <iostream>
#include <stdexcept>

using namespace smartelevator::execution;
namespace {
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x " at line " + std::to_string(__LINE__)); } while (0)
constexpr Binding binding{8, 2, 3, 4, 5, 6};
constexpr Command first{10, 20, 1, -1, 100};
std::string bytes(Message m) {
    auto frame = encode(m);
    CHECK(frame);
    return *frame;
}

// Independent ledgers. No socket, motion model, passenger or controller.
// Only one synthetic response may be held or lost at a time.
struct Pair {
    Session pc{binding, 10}, peer{binding, 10};
    Id tx{}, rx{}, submission{}, accepted{};
    Millis now = 1;
    Command work = first;
    std::optional<std::string> held;

    Message command(Kind k, Command c = {}) { return {k, binding, ++tx, 0, c}; }
    Message response(Kind k, Id reply, Command c = {}, Id value = 0, Millis t = 0) {
        return {k, binding, ++rx, reply, c, t, value};
    }
    void send(Message m, Result expected = Result::applied) {
        const auto frame = bytes(m);
        CHECK(pc.apply(Sender::pc, frame, now) == expected);
        CHECK(peer.apply(Sender::pc, frame, now) == expected);
    }
    void emit(Message m, bool withhold = false, Result expected = Result::applied) {
        const auto frame = bytes(m);
        const auto actual = peer.apply(Sender::peer, frame, now);
        if (actual != expected)
            throw std::runtime_error("Peer kind " + std::to_string(static_cast<unsigned>(m.kind)) +
                    " got " + std::to_string(static_cast<unsigned>(actual)) +
                    " expected " + std::to_string(static_cast<unsigned>(expected)));
        if (m.kind == Kind::accepted && expected == Result::applied) ++accepted;
        if (withhold) {
            CHECK(!held);
            held = frame;
        } else CHECK(pc.apply(Sender::peer, frame, now) == expected);
    }
    void deliver(Result expected = Result::applied) {
        CHECK(held && pc.apply(Sender::peer, *held, now) == expected);
        held.reset();
    }
    void handshake() {
        send(command(Kind::hello));
        CHECK(pc.state() == State::negotiating);
        emit(response(Kind::ready, tx, {}, synthetic_capability));
        CHECK(pc.state() == State::ready);
    }
    void submit() {
        send(command(Kind::submit, work));
        submission = tx;
        CHECK(pc.find(work.operation)->stage == Stage::submitted);
    }
    void start(bool loseAck = false) {
        handshake();
        submit();
        emit(response(Kind::received, submission, work));
        CHECK(pc.find(work.operation)->stage == Stage::received);
        emit(response(Kind::accepted, submission, work), loseAck);
    }
    void status() {
        send(command(Kind::query, work));
        CHECK(pc.awaitingStatus());
        // Replay a missing response in sequence, never a motion command.
        if (held) deliver();
        emit(response(Kind::status, tx, work, static_cast<Id>(peer.find(work.operation)->stage)));
        CHECK(!pc.awaitingStatus());
    }
    void arrive() { emit(response(Kind::arrival, submission, work, 7, now)); }
    void open() { emit(response(Kind::open, submission, work, 1, now)); }
};

void nominal() {
    Pair p;
    p.start();
    p.emit(p.response(Kind::pending, p.submission, first));
    p.send(p.command(Kind::host_link));
    p.emit(p.response(Kind::link, 0));
    const auto* record = p.pc.find(first.operation);
    CHECK(!record->arrival && !record->opening && record->stage == Stage::accepted);
    p.now = 4;
    p.arrive();
    p.now = 6;
    auto opening = p.response(Kind::open, p.submission, first, 1, p.now);
    p.emit(opening, true);
    CHECK(!record->opening);
    p.now = 9;
    p.deliver();
    CHECK(record->opening->occurred == 6 && record->opening->received == 9);
    p.emit(opening, false, Result::duplicate);
    p.emit(p.response(Kind::open, p.submission, first, 1, 6), false, Result::duplicate);
    const auto transfer = p.response(Kind::transfer, p.submission, first, 1, 9);
    p.emit(transfer);
    p.emit(p.response(Kind::transfer, p.submission, first, 1, 9), false, Result::duplicate);
    const auto closure = p.response(Kind::closed, p.submission, first, transfer.sequence, 9);
    p.emit(closure);
    p.emit(closure, false, Result::duplicate);
    const auto completion = p.response(Kind::complete, p.submission, first, closure.sequence);
    p.emit(completion);
    p.emit(completion, false, Result::duplicate);
    CHECK(record->stage == Stage::completed && p.pc.state() == State::ready);
    p.now = 101;
    p.send(p.command(Kind::submit, first), Result::duplicate);
    p.status();
    CHECK(p.accepted == 1 && p.peer.size() == 1);
}

void reconciliation() {
    Pair p;
    p.start(true);
    CHECK(p.peer.find(10)->stage == Stage::accepted && p.pc.find(10)->stage == Stage::received);
    p.now = 9;
    p.status();
    CHECK(p.pc.find(10)->stage == Stage::accepted && !p.pc.find(10)->arrival);
    p.send(p.command(Kind::submit, first), Result::duplicate);
    CHECK(p.accepted == 1);
    Pair missing;
    missing.start(true);
    missing.send(missing.command(Kind::query, first));
    missing.held.reset(); // Peer cannot supply the missing frame.
    auto gap = missing.response(Kind::status, missing.tx, first, static_cast<Id>(Stage::accepted));
    CHECK(missing.pc.apply(Sender::peer, bytes(gap), 3) == Result::sequence);
    CHECK(missing.pc.state() == State::failed && missing.peer.size() == 1);
    Pair late;
    late.start(true);
    late.now = first.expiry;
    late.deliver(Result::expired);
    CHECK(late.pc.state() == State::failed);
    Pair falseStatus;
    falseStatus.start();
    falseStatus.send(falseStatus.command(Kind::query, first));
    falseStatus.emit(falseStatus.response(Kind::status, falseStatus.tx, first,
                     static_cast<Id>(Stage::completed)), false, Result::conflict);
}

void lineage() {
    Pair p;
    p.handshake();
    for (std::size_t i = 0; i < history_limit; ++i) {
        p.submit();
        p.emit(p.response(Kind::rejected, p.submission, p.work, 4));
        CHECK(p.pc.state() == State::ready && p.pc.find(p.work.operation)->rejection == 4);
        ++p.work.operation;
        ++p.work.visit;
        ++p.work.revision;
    }
    p.send(p.command(Kind::submit, first), Result::duplicate);
    p.send(p.command(Kind::submit, p.work), Result::full);
    CHECK(p.pc.size() == history_limit && p.pc.find(10)->stage == Stage::rejected);
    Pair busy;
    busy.start();
    busy.send(busy.command(Kind::submit, {11,21,2,2,100}), Result::busy);
    Pair queries;
    queries.start();
    queries.send(queries.command(Kind::query, first));
    queries.send(queries.command(Kind::query, first), Result::busy);
    for (auto c : {Command{9,21,2,2,100}, Command{11,20,2,2,100}, Command{10,20,1,4,100},
                   Command{10,20,1,-1,101}, Command{11,21,1,4,100}}) {
        Pair conflict;
        conflict.handshake();
        if (c.operation == 11 && c.visit == 21) conflict.work.revision = 2;
        conflict.submit();
        conflict.emit(conflict.response(Kind::rejected, conflict.submission, conflict.work, 2));
        conflict.send(conflict.command(Kind::submit, c), Result::conflict);
    }
    Pair expired;
    expired.handshake();
    expired.now = first.expiry;
    expired.send(expired.command(Kind::submit, first), Result::expired);
}

void evidence() {
    for (auto field : {&Binding::boot, &Binding::session, &Binding::profile, &Binding::profile_tag,
                       &Binding::car, &Binding::run}) {
        Pair p;
        p.start();
        auto m = p.response(Kind::arrival, p.submission, first, 7, 1);
        ++(m.binding.*field);
        CHECK(p.pc.apply(Sender::peer, bytes(m), 1) == Result::identity);
        CHECK(!p.pc.find(10)->arrival);
    }
    for (auto field : {&Command::operation, &Command::visit, &Command::revision, &Command::expiry}) {
        Pair p;
        p.start();
        auto m = p.response(Kind::arrival, p.submission, first, 7, 1);
        ++(m.command.*field);
        CHECK(p.pc.apply(Sender::peer, bytes(m), 1) ==
              (field == &Command::operation ? Result::identity : Result::conflict));
    }
    Pair floor;
    floor.start();
    auto wrong = floor.response(Kind::arrival, floor.submission, first, 7, 1);
    ++wrong.command.floor;
    floor.emit(wrong, false, Result::conflict);
    Pair stale;
    stale.start();
    stale.emit(stale.response(Kind::arrival, stale.submission, first, 7, 1), true);
    stale.now = 12;
    stale.deliver(Result::stale);
    Pair conflict;
    conflict.start();
    conflict.arrive();
    conflict.now = 2;
    conflict.emit(conflict.response(Kind::arrival, conflict.submission, first, 7, 2), false, Result::conflict);
    Pair missing;
    missing.start();
    missing.arrive();
    missing.emit(missing.response(Kind::complete, missing.submission, first, missing.rx), false, Result::unexpected);
    CHECK(missing.pc.find(10)->stage != Stage::completed);
    Pair early;
    early.start();
    early.emit(early.response(Kind::open, early.submission, first, 1, 1), false, Result::unexpected);
    Pair link;
    link.start();
    link.arrive();
    link.now = 12;
    link.emit(link.response(Kind::link, 0));
    link.emit(link.response(Kind::open, link.submission, first, 1, 12), false, Result::unexpected);
}

void interruption() {
    Pair p;
    p.start();
    p.send(p.command(Kind::cancel, first));
    CHECK(p.pc.state() == State::cancelling);
    p.emit(p.response(Kind::cancelled, p.tx, first));
    CHECK(p.pc.find(10)->stage == Stage::cancelled && !p.pc.find(10)->arrival);
    p.send(p.command(Kind::recover));
    p.emit(p.response(Kind::inhibited, p.tx));
    CHECK(p.pc.state() == State::inhibited);
    p.send(p.command(Kind::submit, first), Result::unexpected);
    Pair fault;
    fault.start();
    fault.arrive();
    fault.emit(fault.response(Kind::fault, 0, {}, 3, 1), false, Result::fault);
    CHECK(fault.pc.fault() && fault.pc.fault()->origin == Sender::peer && fault.pc.fault()->reason == 3);
    CHECK(fault.pc.state() == State::failed && fault.pc.find(10)->stage != Stage::completed);
    Pair restart;
    restart.start();
    restart.pc.disconnect();
    CHECK(!restart.pc.reconnect(binding));
    auto fresh = binding;
    ++fresh.session;
    ++fresh.boot;
    CHECK(restart.pc.reconnect(fresh));
    CHECK(restart.pc.state() == State::inhibited && restart.pc.size() == 1);
    CHECK(restart.pc.apply(Sender::pc, bytes({Kind::recover, fresh, 1}), 2) == Result::applied);
    CHECK(restart.pc.apply(Sender::peer, bytes({Kind::inhibited, fresh, 1, 1}), 3) == Result::applied);
    CHECK(restart.pc.state() == State::inhibited && restart.accepted == 1);
    CHECK(restart.pc.apply(Sender::peer, bytes({Kind::link, binding, 2}), 4) == Result::identity);
}

void transferGuards() {
    CHECK(!encode({Kind::transfer, binding, 1, 1, first, 1, 2}));
    auto destination = first;
    destination.destination = 1;
    CHECK(!encode({Kind::transfer, binding, 1, 1, destination, 1, 1}));
    Pair p;
    p.start();
    p.arrive();
    p.open();
    auto missing = p;
    missing.emit(missing.response(Kind::closed, missing.submission, first, missing.rx, 1),
                 false, Result::unexpected);
    auto early = p;
    early.emit(early.response(Kind::complete, early.submission, first, early.rx), false, Result::unexpected);
    auto stale = p;
    stale.now = 12;
    stale.emit(stale.response(Kind::transfer, stale.submission, first, 1, 1), false, Result::stale);
    p.emit(p.response(Kind::transfer, p.submission, first, 3, 1));
    auto conflict = p;
    conflict.emit(conflict.response(Kind::transfer, conflict.submission, first, 1, 1),
                  false, Result::conflict);
    auto wrong = p;
    wrong.emit(wrong.response(Kind::closed, wrong.submission, first, 99, 1), false, Result::unexpected);
    auto interrupted = p;
    interrupted.pc.disconnect();
    auto next = binding;
    ++next.session;
    ++next.boot;
    CHECK(interrupted.pc.reconnect(next));
    CHECK(interrupted.pc.find(10)->transfer && !interrupted.pc.find(10)->closure);
    CHECK(interrupted.pc.state() == State::inhibited);
    p.emit(p.response(Kind::closed, p.submission, first, p.rx, 1));
    p.emit(p.response(Kind::complete, p.submission, first, p.rx));
    CHECK(p.pc.find(10)->transfer->value == 3 && p.pc.state() == State::ready);
}

void guards() {
    Session pc(binding, 10);
    CHECK(pc.apply(Sender::pc, bytes({Kind::hello, binding, 1}), 0) == Result::applied);
    CHECK(pc.apply(Sender::pc, bytes({Kind::ready, binding, 1, 1, {}, 0, 1}), 0) == Result::identity);
    Pair unready;
    unready.send(unready.command(Kind::submit, first), Result::unexpected);
    Pair lostReceipt;
    lostReceipt.handshake();
    lostReceipt.submit();
    lostReceipt.emit(lostReceipt.response(Kind::received, lostReceipt.submission, first), true);
    lostReceipt.now = 10;
    lostReceipt.status();
    CHECK(lostReceipt.pc.find(10)->stage == Stage::received && !lostReceipt.accepted);
    Pair premature;
    premature.handshake();
    premature.submit();
    premature.emit(premature.response(Kind::accepted, premature.submission, first), false, Result::unexpected);
    Pair unknown;
    unknown.handshake();
    unknown.send(unknown.command(Kind::query, first), Result::identity);
    Pair stale;
    stale.start();
    stale.arrive();
    stale.open();
    const auto opening = stale.rx;
    stale.now = 12;
    stale.emit(stale.response(Kind::complete, stale.submission, first, opening), false, Result::unexpected);
    Pair future;
    future.start();
    future.emit(future.response(Kind::arrival, future.submission, first, 7, 2), false, Result::stale);
    Pair cancellation;
    cancellation.start();
    cancellation.now = 101;
    cancellation.send(cancellation.command(Kind::cancel, first));
    cancellation.emit(cancellation.response(Kind::cancelled, cancellation.tx, first));
    CHECK(cancellation.pc.state() == State::inhibited);
    Pair capacity;
    capacity.start();
    capacity.send(capacity.command(Kind::query, first));
    capacity.send({Kind::host_fault, binding, ++capacity.tx, 0, {}, 1, 9}, Result::fault);
    CHECK(capacity.peer.fault() && capacity.peer.fault()->reason == 9);
    Pair backwards;
    backwards.start();
    backwards.now = 0;
    backwards.send(backwards.command(Kind::host_link), Result::stale);
    Pair clash;
    clash.start();
    clash.emit({Kind::link, binding, clash.rx}, false, Result::conflict);
}

void orderingAndCodec() {
    Pair p;
    p.start();
    auto old = p.response(Kind::link, 0);
    p.emit(old);
    p.emit(p.response(Kind::link, 0));
    p.emit(old, false, Result::sequence);
    Pair gap;
    gap.start();
    auto later = gap.response(Kind::pending, gap.submission, first);
    ++later.sequence;
    gap.emit(later, false, Result::sequence);
    Pair bad;
    bad.start();
    bad.emit(bad.response(Kind::pending, 99, first), false, Result::identity);
    Message hello{Kind::hello, binding, 1};
    auto good = bytes(hello);
    auto version = good;
    version.at(13) = '1';
    auto damaged = good;
    damaged.at(17) ^= 1;
    for (const auto& broken : {version, damaged, good.substr(0, good.size()-1), good + good,
                               std::string(max_frame_bytes+1, 'x'), std::string{}}) {
        Session s(binding, 10);
        CHECK(s.apply(Sender::pc, broken, 1) == Result::malformed);
        CHECK(s.apply(Sender::pc, good, 2) == Result::unavailable);
    }
    CHECK(!encode({Kind::hello, binding, 0}));
    CHECK(!encode({Kind::ready, binding, 1, 1, {}, 0, 2}));
    CHECK(!encode({Kind::hello, binding, 1, 0, first}));
    CHECK(!encode({Kind::arrival, binding, 1, 1, first, 1, 3}));
    Session s(binding, 10);
    CHECK(s.apply(Sender::peer, good, 1) == Result::identity);
}
} // namespace

int main() try {
    nominal();
    reconciliation();
    lineage();
    evidence();
    interruption();
    transferGuards();
    guards();
    orderingAndCodec();
    std::cout << "Synthetic execution session: 8 groups passed, session bytes=" << sizeof(Session) << '\n';
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
