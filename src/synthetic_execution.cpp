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
      pc_(binding_, fixtureWindow), peer_(binding_, fixtureWindow), delivery_(delivery) {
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
    require(pc_.apply(Sender::peer, bytes, now_) == wire::Result::applied, "Synthetic delivery rejected");
    if (delivery_ == Delivery::duplicate) {
        require(pc_.apply(Sender::peer, bytes, now_) == wire::Result::duplicate, "Repeated delivery applied");
        ++duplicates_;
    }
}

Acknowledgment SyntheticExecution::submit(const physical::Visit& v) {
    require(!visit_ && pc_.state() == wire::State::ready, "Synthetic visit unavailable");
    command_ = {v.operation, v.visit, v.revision, v.floor, v.expires_ms};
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

void SyntheticExecution::finishOpening(const std::string& bytes) {
    receive(bytes);
    const auto* record = pc_.find(command_.operation);
    require(record && record->opening && record->opening->received == now_, "Missing opening receipt");
    receive(emitFrame(Kind::complete, submission_, command_, rx_));
    require(record->stage == wire::Stage::completed, "Incomplete synthetic opening");
}

Update SyntheticExecution::tick() {
    now_ = static_cast<Time>(std::llround(next() * 1000));
    auto update = MockCar::poll(); // Always advance the local controller and its watchdog first.
    if (deferred_) {
        require(std::holds_alternative<Pending>(update), "Overlapping delayed evidence");
        finishOpening(deferred_->frame);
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
        if (f.kind == K::actual_stop) {
            receive(emitFrame(Kind::arrival, submission_, command_, 7, t));
        } else if (f.kind == K::doors_open) {
            // Hold the entire associated passenger batch until the opening is verified.
            const bool destination = batch->facts.back().kind == K::destination_complete;
            auto opening = emitFrame(Kind::open, submission_, command_, 1, t);
            if (destination) {
                if (delivery_ == Delivery::delayed_open) {
                    deferred_ = Deferred{std::move(*batch), std::move(opening)};
                    return Pending{};
                }
                if (delivery_ == Delivery::lost_open) {
                    receive(emitFrame(Kind::complete, submission_, command_, rx_)); // Sequence gap.
                    throw Error{ErrorCode::conflict, "Missing synthetic opening"};
                }
                if (delivery_ == Delivery::conflict || delivery_ == Delivery::restart) {
                    auto altered = wire::decode(opening);
                    require(altered.has_value(), "Invalid opening frame");
                    if (delivery_ == Delivery::restart) ++altered->binding.boot;
                    else ++altered->command.floor;
                    receive(frame(*altered));
                    throw Error{ErrorCode::conflict, "Invalid synthetic opening"};
                }
                if (delivery_ == Delivery::disconnect)
                    throw Error{ErrorCode::io, "Synthetic disconnect"};
            }
            finishOpening(opening);
        } else if (f.kind != K::motion_started) {
            require(record->stage == wire::Stage::completed, "Transfer without verified opening");
            if (f.kind == K::doors_closed) visit_.reset();
        }
    }
    return update;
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
