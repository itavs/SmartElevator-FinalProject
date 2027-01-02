#pragma once
#include "physical_controller.hpp"
#include <array>
#include <string>
#include <string_view>

namespace smartelevator::execution {
using physical::Id;
using physical::Millis;

// Synthetic protocol v2. No kind grants permission to operate hardware.
enum class Sender { pc, peer };
enum class Kind : unsigned {
    hello = 1, ready, submit, query, cancel, recover, host_link, host_fault,
    received, accepted, rejected, pending, status, arrival, open, complete,
    cancelled, fault, link, inhibited, transfer, closed
};
enum class Stage : unsigned { submitted = 1, received, accepted, rejected, completed, cancelled };
enum class State { fresh, negotiating, ready, active, cancelling, recovering, inhibited, failed };
enum class Result {
    applied, duplicate, busy, full, malformed, identity, sequence, conflict, expired,
    stale, unexpected, unavailable, fault
};

struct Binding {
    Id run, session, boot, car, profile, profile_tag;
};
struct Command {
    Id operation{}, visit{}, revision{};
    std::int64_t floor{};
    Millis expiry{};
    unsigned destination{}; // 0 pickup, 1 destination
};
// Wire fields only. No object memory, passenger identity or journal crosses this boundary.
struct Message {
    Kind kind{};
    Binding binding{};
    Id sequence{}, reply{};
    Command command{};
    Millis occurred{};
    Id value{};
};
constexpr std::size_t max_frame_bytes = 384, history_limit = 8;
constexpr Id synthetic_capability = 1;
std::optional<std::string> encode(const Message&);
std::optional<Message> decode(std::string_view frame);

struct Sample {
    Millis occurred{}, received{};
    Id sequence{}, value{};
};
struct Fault {
    Sender origin;
    Id reason;
    Millis occurred, received;
};
struct Outcome {
    Command command{};
    Id submission{};
    Millis submitted{};
    Stage stage = Stage::submitted;
    std::optional<Sample> arrival, opening, transfer, closure;
    Id rejection{};
};

// Each endpoint validates its own outbound and inbound frames. The caller
// supplies a common scripted clock and an explicit fixture freshness bound.
class Session {
public:
    Session(Binding expected, Millis freshness);
    Result apply(Sender, std::string_view frame, Millis now);
    void disconnect() { state_ = State::failed; }
    bool reconnect(Binding next);
    const std::optional<Fault>& fault() const { return fault_; }
    State state() const { return state_; }
    const Outcome* find(Id operation) const;
    std::size_t size() const { return used_; }
    std::vector<Outcome> outcomes() const { return {history_.begin(), history_.begin() + used_}; }
    std::optional<Millis> activeExpiry() const {
        if (used_ && (state_ == State::active || state_ == State::cancelling))
            return history_[used_ - 1].command.expiry;
        return {};
    }
    // Inspect only after an applied frame. Rejected sessions expose no new input.
    const Message& lastApplied(Sender sender) const { return last_[sender == Sender::pc ? 0 : 1]; }
    bool awaitingStatus() const { return query_ != 0; }

private:
    Result advance(const Message&, Millis);
    Result fail(Result reason) { disconnect(); return reason; }
    std::optional<Fault> fault_;
    Binding binding_;
    Millis freshness_, clock_{};
    State state_ = State::fresh;
    std::array<Outcome, history_limit> history_{};
    std::size_t used_{};
    Id hello_{}, query_{}, queried_{}, cancel_{}, recovery_{};
    std::array<Message, 2> last_{};
};
} // namespace smartelevator::execution
