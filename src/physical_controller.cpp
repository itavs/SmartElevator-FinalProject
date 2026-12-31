#include "smartelevator/physical_controller.hpp"

#include <cmath>
#include <limits>
#include <utility>

namespace smartelevator::physical {
namespace {
constexpr Id last = std::numeric_limits<Id>::max();

bool valid(const Profile& p) {
    if (!p.revision || p.landings.empty() || !p.freshness_ms || !p.link_ms ||
        !std::isfinite(p.maximum_g) || p.maximum_g <= 0 ||
        !std::isfinite(p.minimum_mm) || !std::isfinite(p.maximum_mm) ||
        !std::isfinite(p.tolerance_mm) || p.tolerance_mm <= 0)
        return false;
    const Landing* previous = nullptr;
    for (const auto& l : p.landings) {
        if (!std::isfinite(l.height_mm) || l.height_mm - p.tolerance_mm <= p.minimum_mm ||
            l.height_mm + p.tolerance_mm >= p.maximum_mm)
            return false;
        if (previous && (previous->floor >= l.floor ||
                         previous->height_mm + p.tolerance_mm >= l.height_mm - p.tolerance_mm))
            return false;
        previous = &l;
    }
    return true;
}

bool equal(const Visit& a, const Visit& b) {
    return a.context.boot == b.context.boot && a.context.session == b.context.session &&
           a.context.profile == b.context.profile && a.operation == b.operation &&
           a.visit == b.visit && a.revision == b.revision && a.floor == b.floor &&
           a.expires_ms == b.expires_ms;
}

template<class T> bool good(const Reading<T>& reading) {
    return reading.quality == Quality::valid;
}
} // namespace

Controller::Controller(Profile profile, Id boot)
    : profile_(std::move(profile)), boot_(boot), configured_(valid(profile_) && height(profile_.start).has_value()) {}

std::optional<double> Controller::height(std::int64_t floor) const {
    for (const auto& l : profile_.landings)
        if (l.floor == floor) return l.height_mm;
    return std::nullopt;
}

Reason Controller::check(const Observation& s) const {
    if (s.acquired_ms > now_ || s.heartbeat_ms > now_) return Reason::clock;
    if (!good(s.emergency) || s.emergency.value) return Reason::emergency;
    if (!good(s.protected_drive) || !s.protected_drive.value) return Reason::protection;
    if (!good(s.link) || !s.link.value || now_ - s.heartbeat_ms >= profile_.link_ms)
        return Reason::link;
    if (!good(s.position_mm) || now_ - s.acquired_ms >= profile_.freshness_ms ||
        !std::isfinite(s.position_mm.value) || s.position_mm.value < profile_.minimum_mm ||
        s.position_mm.value > profile_.maximum_mm) return Reason::position;
    if (!good(s.load_g) || !std::isfinite(s.load_g.value) ||
        s.load_g.value < 0 || s.load_g.value > profile_.maximum_g) return Reason::load;
    if (!good(s.upper) || !good(s.lower)) return Reason::limit;
    if (s.upper.value && s.lower.value) return Reason::disagreement;
    if (s.upper.value || s.lower.value) return Reason::limit;
    if (profile_.encoder_required || s.encoder_consistent.quality != Quality::not_applicable) {
        if (!good(s.encoder_consistent) || !s.encoder_consistent.value) return Reason::encoder;
    }
    if (!good(s.door) || (s.door.value != Door::closed && s.door.value != Door::open &&
                          s.door.value != Door::opening_or_closing)) return Reason::door;
    if (!good(s.motion)) return Reason::motion;
    if (!good(s.held)) return Reason::hold;
    if (s.motion.value != Motion::rest && s.held.value) return Reason::disagreement;
    return Reason::none;
}

bool Controller::secured() const {
    return configured_ && sample_ && check(*sample_) == Reason::none &&
           sample_->motion.value == Motion::rest && sample_->held.value;
}

Reason Controller::guard() const {
    if (!sample_) return Reason::position;
    const auto& s = *sample_;
    const auto problem = check(s);
    if (problem != Reason::none) return problem;
    const bool doors = state_ == State::opening || state_ == State::service || state_ == State::closing;
    if ((!doors && s.door.value != Door::closed) ||
        (state_ == State::service && s.door.value != Door::open)) return Reason::door;
    if (active_ && now_ >= active_->expires_ms) return Reason::expired;
    if (state_ == State::starting || state_ == State::moving || state_ == State::stopping) {
        if (s.motion.value != Motion::rest && s.motion.value != (upward_ ? Motion::up : Motion::down))
            return Reason::motion;
        const double remaining = upward_ ? destination_ - s.position_mm.value : s.position_mm.value - destination_;
        if (remaining < -profile_.tolerance_mm ||
            (state_ == State::stopping && remaining > profile_.tolerance_mm)) return Reason::position;
    } else {
        if (s.motion.value != Motion::rest) return Reason::motion;
        if (!s.held.value) return Reason::hold;
        if (std::abs(s.position_mm.value - resting_) > profile_.tolerance_mm) return Reason::position;
    }
    return Reason::none;
}

Need Controller::need() const {
    switch (state_) {
    case State::inhibited: return Need::readiness;
    case State::ready: return Need::visit;
    case State::starting: return Need::motion;
    case State::moving: return Need::target;
    case State::stopping: return Need::rest_and_hold;
    case State::holding: return Need::open_authority;
    case State::opening: return Need::open_door;
    case State::service: return Need::service_release;
    case State::closing: return Need::closed_door;
    case State::fault: return Need::recovery;
    }
    return Need::recovery;
}

// All state changes pass through this record boundary.
Transition Controller::result(State next, Outcome outcome, Action action, Reason why) {
    const auto before = state_;
    state_ = next;
    return {now_, before, next, outcome, action, why, need(), active_};
}

Transition Controller::reject(Reason why) {
    return result(state_, Outcome::rejected, Action::none, why);
}

Transition Controller::trip(Reason why) {
    fault_ = why;
    if (faults_ != last) ++faults_;
    barrier_ = now_;
    sample_.reset(); // A stop request cannot certify rest.
    return result(State::fault, Outcome::tripped, Action::stop_and_inhibit, why);
}

Transition Controller::dispatch(const Visit& v) {
    if (v.context.boot != boot_ || v.context.session != session_ || v.context.profile != profile_.revision)
        return reject(Reason::unauthorized);
    for (const auto* entry : {&active_, &completed_}) {
        if (*entry && (*entry)->operation == v.operation)
            return equal(**entry, v) ? result(state_, Outcome::replay) : reject(Reason::conflict);
    }
    if (state_ != State::ready) return reject(Reason::unexpected);
    if (v.expires_ms <= now_) return reject(Reason::expired);
    if (completed_ && (completed_->operation == last || completed_->visit == last))
        return reject(Reason::exhausted);
    if (!v.revision || v.operation != (completed_ ? completed_->operation + 1 : 1) ||
        v.visit != (completed_ ? completed_->visit + 1 : 1) ||
        (completed_ && v.revision < completed_->revision)) return reject(Reason::order);
    auto target = height(v.floor);
    if (!target) return reject(Reason::unauthorized);
    active_ = v;
    destination_ = *target;
    barrier_ = now_;
    if (destination_ == resting_)
        return result(State::stopping, Outcome::accepted, Action::stop_and_hold);
    progress_ = sample_->position_mm.value;
    upward_ = destination_ > resting_;
    return result(State::starting, Outcome::accepted, upward_ ? Action::up : Action::down);
}

Transition Controller::doorCommand(const Visit& v, bool opening) {
    if (completed_ && equal(*completed_, v)) return result(state_, Outcome::replay);
    if (!active_ || !equal(*active_, v)) return reject(Reason::unauthorized);
    if (state_ == State::closing || (opening && (state_ == State::opening || state_ == State::service)))
        return result(state_, Outcome::replay);
    if (state_ != (opening ? State::holding : State::service)) return reject(Reason::unexpected);
    barrier_ = now_;
    const auto action = opening ? Action::open : Action::close;
    return result(opening ? State::opening : State::closing, Outcome::accepted,
                  profile_.actuated_doors ? action : Action::none);
}

Transition Controller::observe(const Observation& s) {
    const bool blocked = state_ == State::fault || state_ == State::inhibited;
    const auto error = check(s);
    if (error != Reason::none) return trip(error);
    if (sample_ && (s.acquired_ms <= sample_->acquired_ms || s.heartbeat_ms < sample_->heartbeat_ms))
        return trip(Reason::clock);
    if (blocked && state_ == State::fault && s.acquired_ms <= barrier_)
        return reject(Reason::clock);
    sample_ = s;
    if (blocked) {
        if (s.motion.value != Motion::rest) return trip(Reason::motion);
        if (!secured() || s.door.value != Door::closed)
            return reject(!secured() ? Reason::hold : Reason::door);
        return result(state_, Outcome::accepted, Action::inhibit);
    }

    const auto violation = guard();
    if (violation != Reason::none) return trip(violation);
    if (state_ == State::starting || state_ == State::moving || state_ == State::stopping) {
        // Compare against the furthest observation to catch cumulative reversal.
        if (destination_ != resting_) {
            const double advance = upward_ ? s.position_mm.value - progress_ : progress_ - s.position_mm.value;
            if (advance < -profile_.tolerance_mm) return trip(Reason::motion);
            if (advance > 0) progress_ = s.position_mm.value;
        }
        const bool at_target = std::abs(s.position_mm.value - destination_) <= profile_.tolerance_mm;
        if (state_ == State::stopping) {
            if (destination_ == resting_ && s.motion.value != Motion::rest) return trip(Reason::motion);
            if (s.acquired_ms > barrier_ && secured()) {
                resting_ = destination_;
                return result(State::holding);
            }
        } else if (s.acquired_ms <= barrier_) {
            return trip(Reason::clock);
        } else if (state_ == State::starting && s.motion.value == Motion::rest) {
            if (std::abs(s.position_mm.value - resting_) > profile_.tolerance_mm)
                return trip(Reason::motion);
        } else if (at_target) {
            barrier_ = now_;
            return result(State::stopping, Outcome::accepted, Action::stop_and_hold);
        } else if (s.motion.value == Motion::rest) {
            return trip(Reason::motion);
        } else {
            return result(State::moving);
        }
    }
    if (state_ == State::opening && s.door.value == Door::open && s.acquired_ms > barrier_)
        return result(State::service);
    if (state_ == State::closing && s.door.value == Door::closed && s.acquired_ms > barrier_) {
        auto record = result(State::ready);
        completed_ = active_;
        active_.reset();
        return record;
    }
    return result(state_);
}

Transition Controller::process(Millis now, const Event& event) {
    if (now < now_) return trip(Reason::clock);
    now_ = now;
    if (auto restart = std::get_if<Restart>(&event)) {
        if (restart->boot <= boot_) return trip(Reason::unauthorized);
        boot_ = restart->boot;
        return trip(Reason::restart);
    }
    if (std::holds_alternative<Interrupt>(event)) return trip(Reason::interruption);
    if (!configured_ || !boot_) return reject(Reason::configuration);

    // Check the old watchdogs before accepting a replacement sample.
    const bool blocked = state_ == State::fault || state_ == State::inhibited;
    if (!blocked) {
        const auto violation = guard();
        if (violation != Reason::none) return trip(violation);
    }
    if (auto reading = std::get_if<Observation>(&event)) return observe(*reading);
    if (std::holds_alternative<Tick>(event))
        return result(state_, Outcome::accepted, blocked ? Action::inhibit : Action::none);
    if (auto enable = std::get_if<Enable>(&event)) {
        if (!blocked) return reject(Reason::unexpected);
        const auto& ctx = enable->context;
        if (!enable->supervisor || !enable->reconciled || ctx.boot != boot_ ||
            ctx.profile != profile_.revision || ctx.session <= session_)
            return reject(Reason::unauthorized);
        if (!secured() || sample_->door.value != Door::closed) return reject(Reason::hold);
        if (state_ == State::fault && sample_->heartbeat_ms <= barrier_) return reject(Reason::link);
        for (const auto& landing : profile_.landings) {
            if (!session_ && landing.floor != profile_.start) continue;
            if (std::abs(sample_->position_mm.value - landing.height_mm) > profile_.tolerance_mm) continue;
            session_ = ctx.session;
            resting_ = landing.height_mm;
            active_.reset();
            completed_.reset();
            return result(State::ready);
        }
        return reject(Reason::position);
    }
    if (blocked) return reject(Reason::unauthorized);
    if (auto visit = std::get_if<Visit>(&event)) return dispatch(*visit);
    if (auto open = std::get_if<Open>(&event)) return doorCommand(open->work, true);
    if (auto release = std::get_if<ServiceRelease>(&event)) return doorCommand(release->work, false);
    return reject(Reason::unexpected);
}
} // namespace smartelevator::physical
