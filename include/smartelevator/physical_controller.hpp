#pragma once

#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

namespace smartelevator::physical {
using Id = std::uint64_t;
using Millis = std::uint64_t;

struct Landing {
    std::int64_t floor;
    double height_mm; // Normalized positive upwards, served floors only.
};

struct Profile {
    Id revision;
    std::vector<Landing> landings;
    std::int64_t start;
    double minimum_mm, maximum_mm, tolerance_mm, maximum_g;
    Millis freshness_ms, link_ms;
    bool encoder_required, actuated_doors;
};

enum class Quality { valid, missing, invalid, stale, contradictory, not_applicable };
template<class T> struct Reading {
    Quality quality = Quality::missing;
    T value{};
};
enum class Motion { rest, up, down };
enum class Door { closed, opening_or_closing, open };

// One coherent acquisition. Link progress has its own independent clock.
struct Observation {
    Millis acquired_ms{}, heartbeat_ms{};
    Reading<double> position_mm, load_g;
    Reading<Motion> motion;
    Reading<Door> door;
    Reading<bool> upper, lower, emergency, protected_drive, held, link, encoder_consistent;
};

struct Context {
    Id boot, session, profile;
};
struct Visit {
    Context context;
    Id operation, visit, revision;
    std::int64_t floor;
    Millis expires_ms;
};
struct Enable {
    Context context;
    bool supervisor, reconciled;
};
struct Open { Visit work; };
struct ServiceRelease { Visit work; }; // PC permission to close, no passenger data.
struct Restart { Id boot; };
struct Tick {};
struct Interrupt {};
using Event = std::variant<Tick, Observation, Enable, Visit, Open, ServiceRelease, Restart, Interrupt>;

enum class State { inhibited, ready, starting, moving, stopping, holding, opening, service, closing, fault };
enum class Action { none, inhibit, up, down, stop_and_hold, open, close, stop_and_inhibit };
enum class Outcome { accepted, rejected, replay, tripped };
enum class Reason {
    none, configuration, unexpected, unauthorized, expired, conflict, order, exhausted,
    clock, position, motion, load, door, limit, emergency, protection, hold, link,
    encoder, disagreement, restart, interruption
};
enum class Need { readiness, visit, motion, target, rest_and_hold, open_authority,
                  open_door, service_release, closed_door, recovery };
struct Transition {
    Millis time_ms;
    State before, after;
    Outcome outcome;
    Action action;
    Reason reason;
    Need next;
    std::optional<Visit> work;
};

class Controller {
  public:
    Controller(Profile profile, Id boot);
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;
    Transition process(Millis now, const Event& event);
    State state() const { return state_; }
    Reason lastFault() const { return fault_; }
    Id faultCount() const { return faults_; }
    const std::optional<Visit>& incomplete() const { return active_; }
    const std::optional<Observation>& observation() const { return sample_; }
    bool secured() const;

  private:
    std::optional<double> height(std::int64_t floor) const;
    Reason check(const Observation& sample) const;
    Reason guard() const;
    Need need() const;
    Transition result(State next, Outcome outcome = Outcome::accepted,
                      Action action = Action::none, Reason reason = Reason::none);
    Transition reject(Reason why);
    Transition trip(Reason why);
    Transition observe(const Observation& sample);
    Transition dispatch(const Visit& visit);
    Transition doorCommand(const Visit& visit, bool opening);

    const Profile profile_;
    Id boot_, session_ = 0, faults_ = 0;
    bool configured_, upward_ = false;
    State state_ = State::inhibited;
    Reason fault_ = Reason::none;
    Millis now_ = 0, barrier_ = 0;
    std::optional<Observation> sample_;
    std::optional<Visit> active_, completed_;
    double destination_ = 0, resting_ = 0, progress_ = 0;
};
} // namespace smartelevator::physical
