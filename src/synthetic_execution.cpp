#include "synthetic_execution.hpp"
#include <cmath>

namespace smartelevator::hybrid::detail {
using wire::Kind;
using wire::Sender;
namespace {
std::string frame(const wire::Message& m) {
    auto bytes = wire::encode(m);
    require(bytes.has_value(), "Invalid synthetic frame");
    return std::move(*bytes);
}
constexpr double passengerKg = 70;
constexpr physical::Millis fixtureWindow = 250; // Shared test clock only.
}

SyntheticExecution::SyntheticExecution(const SimulationConfig& c, const physical::mock::Config& m,
                                       Script script, Report& report, Delivery delivery)
    : MockCar(c, m, compatible(c, m, passengerKg), script, report),
      binding_{1, context().session, context().boot, 1, context().profile, 1},
      pc_(binding_, fixtureWindow), peer_(binding_, fixtureWindow), planRef_(report.mock_plan), delivery_(delivery) {
    const auto hello = send(Kind::hello);
    receive(emitFrame(Kind::ready, hello, {}, wire::synthetic_capability));
}

physical::Id SyntheticExecution::send(Kind kind, wire::Command command) {
    auto bytes = frame({kind, binding_, ++tx_, 0, command});
    require(pc_.apply(Sender::pc, bytes, now_) == wire::Result::applied &&
            peer_.apply(Sender::pc, bytes, now_) == wire::Result::applied, "Synthetic command rejected");
    if (delivery_ == Delivery::duplicate && kind == Kind::submit) {
        require(peer_.apply(Sender::pc, bytes, now_) == wire::Result::duplicate, "Command replay");
        ++duplicates_;
    }
    return tx_;
}

std::string SyntheticExecution::emitFrame(Kind k, Id reply, wire::Command c, Id value, Time t) {
    auto bytes = frame({k, binding_, ++rx_, reply, c, t, value});
    require(peer_.apply(Sender::peer, bytes, now_) == wire::Result::applied, "Synthetic peer rejected update");
    return bytes;
}

void SyntheticExecution::receive(const std::string& bytes) {
    const auto result = pc_.apply(Sender::peer, bytes, now_);
    require(result != wire::Result::identity, "Synthetic session identity mismatch");
    require(result != wire::Result::sequence, "Synthetic sequence gap");
    require(result == wire::Result::applied, "Synthetic delivery rejected");
    if (delivery_ == Delivery::duplicate) {
        require(pc_.apply(Sender::peer, bytes, now_) == wire::Result::duplicate, "Repeated delivery applied");
        ++duplicates_;
    }
}

Acknowledgment SyntheticExecution::submit(const physical::Visit& v) {
    require(!visit_ && pc_.state() == wire::State::ready, "Synthetic visit unavailable");
    require(!planRef_.work.empty(), "No visit to submit");
    command_ = {v.operation, v.visit, v.revision, v.floor, v.expires_ms,
                planRef_.work.front().pickup ? 0u : 1u};
    submission_ = send(Kind::submit, command_);
    receive(emitFrame(Kind::received, submission_, command_));
    const auto* admitted = peer_.find(v.operation);
    require(admitted && admitted->stage == wire::Stage::received, "Missing submission");
    const auto& c = admitted->command;
    physical::Visit decoded{context(), c.operation, c.visit, c.revision, c.floor, c.expiry};
    require(correlated(v, decoded), "Synthetic visit mismatch");
    visit_ = decoded;
    const auto ack = MockCar::submit(decoded);
    ++dispatches_;
    require(ack.stage == Receipt::accepted && correlated(v, ack.visit), "Mock did not accept visit");
    auto accepted = emitFrame(Kind::accepted, submission_, command_);
    if (delivery_ == Delivery::lost_ack) {
        // Original transmission is lost. Query and redeliver only the cached reply.
        const auto query = send(Kind::query, command_);
        receive(accepted);
        receive(emitFrame(Kind::status, query, command_, static_cast<Id>(admitted->stage)));
    } else receive(accepted);
    require(pc_.find(v.operation)->stage == wire::Stage::accepted, "Unconfirmed visit");
    return ack;
}

void SyntheticExecution::deliver(Kind kind, const std::string& bytes) {
    receive(bytes);
    const auto* record = pc_.find(command_.operation);
    require(record && record->stage == wire::Stage::accepted, "Missing accepted visit");
    if (kind == Kind::closed) {
        require(record->closure.has_value(), "Missing closure");
        receive(emitFrame(Kind::complete, submission_, command_, record->closure->sequence));
        require(record->stage == wire::Stage::completed, "Incomplete synthetic visit");
        visit_.reset();
    }
}

Update SyntheticExecution::tick() {
    now_ = static_cast<Time>(std::llround(next() * 1000));
    auto update = MockCar::poll(); // Always advance the local controller and its watchdog first.
    if (deferred_) {
        require(std::holds_alternative<Pending>(update), "Overlapping delayed evidence");
        deliver(deferred_->kind, deferred_->frame);
        update = std::move(deferred_->batch);
        deferred_.reset();
        return update;
    }
    auto* batch = std::get_if<Evidence>(&update);
    if (!batch) return update;
    require(visit_ && correlated(*visit_, batch->visit), "Unbound synthetic batch");
    const auto* record = pc_.find(command_.operation);
    require(record && !batch->facts.empty(), "Missing operation");
    using K = EventKind;
    for (const auto& f : batch->facts) {
        const auto t = static_cast<Time>(std::llround(f.occurred_s * 1000));
        require(f.kind == K::motion_started || f.floor == command_.floor, "Unexpected synthetic floor");
        if (f.kind == K::motion_started) continue;
        if (f.kind == K::pickup || f.kind == K::destination_complete) {
            require(record->opening && record->opening->occurred == t, "Service without opening");
            continue;
        }
        Kind kind;
        Id value;
        switch (f.kind) {
        case K::actual_stop: kind = Kind::arrival; value = 7; break;
        case K::doors_open: kind = Kind::open; value = 1; break;
        case K::boarding_complete: kind = Kind::transfer; value = 1; break;
        case K::physical_exit: kind = Kind::transfer; value = 2; break;
        case K::pickup_failed: kind = Kind::transfer; value = 3; break;
        case K::doors_closed:
            require(record->transfer.has_value(), "Closure without transfer");
            kind = Kind::closed;
            value = record->transfer->sequence;
            break;
        default: throw Error{ErrorCode::conflict, "Unknown synthetic fact"};
        }
        auto bytes = emitFrame(kind, submission_, command_, value, t);
        if (command_.destination) {
            const bool opening = kind == Kind::open;
            const bool exiting = kind == Kind::transfer;
            const bool closing = kind == Kind::closed;
            if ((opening && delivery_ == Delivery::delayed_open) ||
                (exiting && delivery_ == Delivery::delayed_exit) ||
                (closing && delivery_ == Delivery::delayed_close)) {
                require(!opening || batch->facts.back().kind == K::destination_complete,
                        "Missing local destination match");
                deferred_ = Deferred{kind, std::move(*batch), std::move(bytes)};
                return Pending{};
            }
            if ((opening && delivery_ == Delivery::lost_open) ||
                (exiting && delivery_ == Delivery::lost_exit) ||
                (closing && delivery_ == Delivery::lost_close)) {
                receive(emitFrame(Kind::link, 0)); // Expose the sequence gap without inventing service.
                throw Error{ErrorCode::conflict, "Missing synthetic evidence"};
            }
            if ((opening && (delivery_ == Delivery::conflict || delivery_ == Delivery::restart)) ||
                (closing && delivery_ == Delivery::restart_close)) {
                auto altered = wire::decode(bytes);
                require(altered.has_value(), "Invalid evidence frame");
                if (delivery_ == Delivery::conflict) ++altered->command.floor;
                else ++altered->binding.boot;
                bytes = frame(*altered);
            }
            if ((opening && delivery_ == Delivery::disconnect) ||
                (exiting && delivery_ == Delivery::disconnect_exit))
                throw Error{ErrorCode::io, "Synthetic disconnect"};
        }
        deliver(kind, bytes);
    }
    return update;
}

ElevatorDisplay SyntheticExecution::display(double now, View& view) const {
    view.session = SessionView{pc_.state(), fixtureWindow, pc_.outcomes(), duplicates_};
    return MockCar::display(now, view);
}

Update SyntheticExecution::poll() {
    try {
        return tick();
    } catch (const Error& e) {
        pc_.disconnect();
        peer_.disconnect();
        return e;
    }
}

void SyntheticExecution::interrupt(double now) {
    MockCar::interrupt(now);
    now_ = static_cast<Time>(std::llround(now * 1000));
    if (pc_.state() == wire::State::active && peer_.state() == wire::State::active) {
        const auto cancel = send(Kind::cancel, command_);
        receive(emitFrame(Kind::cancelled, cancel, command_));
    } else {
        pc_.disconnect();
        peer_.disconnect();
    }
    deferred_.reset();
}
} // namespace smartelevator::hybrid::detail
