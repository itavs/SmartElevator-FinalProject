#include "smartelevator/mock_hardware.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace smartelevator::physical::mock {
namespace {
double position(const Config& c, std::int64_t floor) {
    for (auto l : c.car.landings)
        if (l.floor == floor) return l.height_mm;
    throw std::invalid_argument("Missing synthetic landing");
}
} // namespace

Devices::Devices(const Config& c) : config_(c) {
    plant_.mm = position(c, c.car.start);
}

void Devices::apply(const Transition& r) {
    switch (r.action) {
    case Action::up:
    case Action::down:
        if (!r.work) throw std::logic_error("Drive action without a visit");
        plant_.motion = r.action == Action::up ? Motion::up : Motion::down;
        plant_.held = false;
        break;
    case Action::stop_and_inhibit:
    case Action::inhibit:
        pending_.reset();
        [[fallthrough]];
    case Action::stop_and_hold:
        plant_.motion = Motion::rest;
        plant_.speed = 0;
        plant_.held = true;
        break;
    case Action::open:
    case Action::close:
        pending_ = r.action == Action::open ? Door::open : Door::closed;
        break;
    case Action::none: break;
    }
}

void Devices::advance(Millis elapsed) {
    if (plant_.motion == Motion::rest || !elapsed) return;
    const double dt = static_cast<double>(elapsed) / 1000;
    const bool up = plant_.motion == Motion::up;
    plant_.speed = std::min(config_.speed, plant_.speed + config_.acceleration * dt);
    // Only the travel envelope bounds displacement. A missed stop must be observable.
    const double delta = plant_.speed * dt;
    plant_.mm = std::clamp(plant_.mm + (up ? delta : -delta),
                           config_.car.minimum_mm, config_.car.maximum_mm);
}

std::optional<Observation> Devices::sample(Millis now, Step step) {
    const auto fault = step.injection;
    if (step.grams) plant_.grams = *step.grams;
    if (pending_ && fault != Injection::stuck_door) {
        plant_.door = *pending_;
        pending_.reset();
    }
    if (fault == Injection::manual_open || fault == Injection::manual_close) {
        if (config_.car.actuated_doors) throw std::invalid_argument("Manual stimulus requires manual mode");
        plant_.door = fault == Injection::manual_open ? Door::open : Door::closed;
    }
    if (fault == Injection::unexpected_open) plant_.door = Door::open;
    if (fault == Injection::no_frame) return std::nullopt;
    if (fault == Injection::stale) {
        if (!previous_) throw std::invalid_argument("No previous acquisition");
        auto old = *previous_;
        old.position_mm.quality = Quality::stale;
        return old;
    }
    if (fault != Injection::no_link_progress) heartbeat_ = now;
    const auto& p = config_.car;
    Observation s{};
    s.acquired_ms = now;
    s.heartbeat_ms = heartbeat_;
    s.position_mm = {Quality::valid, plant_.mm};
    s.load_g = {Quality::valid, plant_.grams};
    s.motion = {Quality::valid, plant_.motion};
    s.door = {Quality::valid, plant_.door};
    s.held = {Quality::valid, plant_.held && fault != Injection::lost_hold};
    s.upper = {Quality::valid, plant_.mm >= p.maximum_mm || fault == Injection::upper || fault == Injection::conflict};
    s.lower = {Quality::valid, plant_.mm <= p.minimum_mm || fault == Injection::lower || fault == Injection::conflict};
    s.link = {Quality::valid, true};
    s.emergency = {Quality::valid, fault == Injection::emergency};
    s.protected_drive = {Quality::valid, fault != Injection::protection_loss};
    s.encoder_consistent = {p.encoder_required ? Quality::valid : Quality::not_applicable,
                            p.encoder_required && fault != Injection::encoder_fault};
    if (fault == Injection::missing) s.position_mm.quality = Quality::missing;
    if (fault == Injection::contradictory) s.position_mm.quality = Quality::contradictory;
    if (fault == Injection::invalid_range)
        s.position_mm = {Quality::invalid, std::nextafter(p.maximum_mm, INFINITY)};
    if (fault == Injection::reverse)
        s.motion.value = plant_.motion == Motion::up ? Motion::down : Motion::up;
    previous_ = s;
    return s;
}
} // namespace smartelevator::physical::mock
