#include "smartelevator/execution_session.hpp"
#include "smartelevator/transport.hpp"
#include <charconv>
#include <limits>
#include <tuple>

namespace smartelevator::execution {
namespace {
auto fields(const Binding& b) {
    return std::tie(b.run, b.session, b.boot, b.car, b.profile, b.profile_tag);
}
auto fields(const Command& c) {
    return std::tie(c.operation, c.visit, c.revision, c.floor, c.expiry, c.destination);
}
bool valid(const Binding& b) {
    return b.run && b.session && b.boot && b.car && b.profile && b.profile_tag;
}
bool host(Kind kind) { return kind == Kind::hello || (kind >= Kind::submit && kind <= Kind::host_fault); }

bool shape(const Message& m) {
    const auto k = m.kind;
    if (k < Kind::hello || k > Kind::closed || !valid(m.binding) || !m.sequence) return false;
    const bool scoped = (k >= Kind::submit && k <= Kind::cancel) ||
                        (k >= Kind::received && k <= Kind::cancelled) || k == Kind::transfer || k == Kind::closed;
    const auto& c = m.command;
    if (scoped) {
        if (!c.operation || !c.visit || !c.revision || !c.expiry || c.destination > 1) return false;
    } else if (fields(c) != fields(Command{})) return false;
    const bool response = k == Kind::ready || k == Kind::inhibited || (!host(k) && scoped);
    if (response != (m.reply != 0)) return false;
    if (k != Kind::arrival && k != Kind::open && k != Kind::fault && k != Kind::host_fault &&
        k != Kind::transfer && k != Kind::closed && m.occurred) return false;
    switch (k) {
    case Kind::ready: return m.value == synthetic_capability;
    case Kind::fault: case Kind::host_fault: case Kind::rejected: return m.value > 0 && m.value <= 255;
    case Kind::status: return m.value >= 1 && m.value <= static_cast<unsigned>(Stage::cancelled);
    case Kind::transfer: return c.destination ? m.value == 2 : (m.value == 1 || m.value == 3);
    case Kind::closed: case Kind::complete: return m.value != 0; // Prior sample sequence.
    case Kind::arrival: return m.value == 7; // Synthetic presence, rest and holding.
    case Kind::open: return m.value == 1; // Synthetic sufficient opening.
    default: return !m.value;
    }
}

// Accidental corruption detection only. Never used for authentication.
std::uint32_t checksum(std::string_view data) {
    std::uint32_t crc = 0xffffffffu;
    for (unsigned char byte : data) {
        crc ^= byte;
        for (int i = 0; i < 8; ++i) crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
    }
    return ~crc;
}

template<class T> bool take(std::string_view& text, T& field) {
    auto end = text.find(' ');
    if (!end || end == text.npos) return false;
    const auto result = std::from_chars(text.data(), text.data() + end, field);
    if (result.ec != std::errc{} || result.ptr != text.data() + end) return false;
    text.remove_prefix(end + 1);
    return true;
}
} // namespace

std::optional<std::string> encode(const Message& m) {
    if (!shape(m)) return {};
    std::string s = "EXEC-SYN/2 ";
    auto add = [&](auto v) { s += std::to_string(v) + " "; };
    add(static_cast<unsigned>(m.kind));
    const auto& b = m.binding;
    add(b.run); add(b.session); add(b.boot); add(b.car); add(b.profile); add(b.profile_tag);
    add(m.sequence); add(m.reply);
    const auto& c = m.command;
    add(c.operation); add(c.visit); add(c.revision); add(c.floor); add(c.expiry); add(c.destination);
    add(m.occurred); add(m.value);
    s += std::to_string(checksum(s));
    if (s.size() + 4 > max_frame_bytes) return {};
    auto frame = transport::encodeFrame(s);
    if (auto* bytes = std::get_if<std::string>(&frame)) return std::move(*bytes);
    return {};
}

std::optional<Message> decode(std::string_view frame) {
    if (frame.size() < 5 || frame.size() > max_frame_bytes) return {};
    // Reject large declared lengths before the shared decoder reserves storage.
    std::uint32_t declared = 0;
    for (unsigned char byte : frame.substr(0, 4)) declared = (declared << 8) | byte;
    if (declared != frame.size() - 4) return {};
    transport::FrameDecoder decoder;
    auto result = decoder.feed(frame);
    auto* parts = std::get_if<std::vector<std::string>>(&result);
    if (!parts || parts->size() != 1 || std::holds_alternative<Error>(decoder.finish())) return {};
    std::string_view s = parts->front();
    constexpr std::string_view prefix = "EXEC-SYN/2 ";
    if (s.substr(0, prefix.size()) != prefix) return {};
    s.remove_prefix(prefix.size());
    Message m;
    auto& b = m.binding;
    auto& c = m.command;
    unsigned kind{};
    if (!take(s, kind) || !take(s, b.run) || !take(s, b.session) || !take(s, b.boot) ||
        !take(s, b.car) || !take(s, b.profile) || !take(s, b.profile_tag) ||
        !take(s, m.sequence) || !take(s, m.reply) || !take(s, c.operation) || !take(s, c.visit) ||
        !take(s, c.revision) || !take(s, c.floor) || !take(s, c.expiry) || !take(s, c.destination) ||
        !take(s, m.occurred) || !take(s, m.value)) return {};
    m.kind = static_cast<Kind>(kind);
    auto canonical = encode(m);
    if (!canonical || *canonical != frame) return {};
    return m;
}

Session::Session(Binding expected, Millis freshness) : binding_(expected), freshness_(freshness) {
    if (!valid(expected) || !freshness) disconnect();
}

const Outcome* Session::find(Id operation) const {
    for (std::size_t i = 0; i < used_; ++i)
        if (history_[i].command.operation == operation) return &history_[i];
    return nullptr;
}

bool Session::reconnect(Binding next) {
    if (state_ != State::failed || !valid(next) || !freshness_ ||
        next.session <= binding_.session || next.car != binding_.car ||
        next.run != binding_.run || next.profile != binding_.profile ||
        next.profile_tag != binding_.profile_tag) return false;
    // Retain the interrupted run for inspection. No resumption in this revision.
    binding_ = next;
    last_ = {};
    query_ = queried_ = cancel_ = recovery_ = 0;
    state_ = State::inhibited;
    return true;
}

Result Session::apply(Sender source, std::string_view frame, Millis now) {
    if (state_ == State::failed) return Result::unavailable;
    auto decoded = decode(frame);
    if (!decoded) return fail(Result::malformed);
    const auto& m = *decoded;
    if (source != (host(m.kind) ? Sender::pc : Sender::peer)) return fail(Result::identity);
    if (fields(m.binding) != fields(binding_)) return fail(Result::identity);
    if (now < clock_) return fail(Result::stale);
    clock_ = now;
    auto& last = last_[host(m.kind) ? 0 : 1];
    if (last.sequence == m.sequence) {
        // Binding, direction and canonical encoding have already been checked.
        const bool identical = last.kind == m.kind && last.reply == m.reply &&
            fields(last.command) == fields(m.command) && last.occurred == m.occurred &&
            last.value == m.value;
        return identical ? Result::duplicate : fail(Result::conflict);
    }
    if (last.sequence == std::numeric_limits<Id>::max() || m.sequence != last.sequence + 1)
        return fail(Result::sequence);
    last = m;
    return advance(m, now);
}

Result Session::advance(const Message& m, Millis now) {
    const auto k = m.kind;
    const auto& c = m.command;
    if (k == Kind::fault || k == Kind::host_fault) {
        fault_ = Fault{host(k) ? Sender::pc : Sender::peer, m.value, m.occurred, now};
        return fail(Result::fault);
    }
    if (k == Kind::host_link || k == Kind::link) return Result::applied;
    if (k == Kind::recover && state_ == State::inhibited) {
        recovery_ = m.sequence;
        state_ = State::recovering;
        return Result::applied;
    }
    if (k == Kind::inhibited && state_ == State::recovering && m.reply == recovery_) {
        state_ = State::inhibited;
        return Result::applied;
    }
    if (k == Kind::hello && state_ == State::fresh) {
        hello_ = m.sequence;
        state_ = State::negotiating;
        return Result::applied;
    }
    if (k == Kind::ready && state_ == State::negotiating && m.reply == hello_) {
        state_ = State::ready;
        return Result::applied;
    }
    if (state_ != State::ready && state_ != State::active && state_ != State::cancelling)
        return fail(Result::unexpected);

    const auto* known = find(c.operation);
    if (known && fields(known->command) != fields(c)) return fail(Result::conflict);
    if (k == Kind::submit) {
        if (known) return Result::duplicate;
        if (used_) {
            const auto& prev = history_[used_-1].command;
            if (c.operation <= prev.operation || c.visit <= prev.visit || c.revision < prev.revision)
                return fail(Result::conflict);
        }
        if (now >= c.expiry) return fail(Result::expired);
        if (used_ == history_limit) return fail(Result::full);
        if (state_ != State::ready || query_) return fail(Result::busy);
        auto& record = history_[used_++];
        record.command = c;
        record.submission = m.sequence;
        record.submitted = now;
        state_ = State::active;
        return Result::applied;
    }
    if (!known) return fail(Result::identity);
    if (k == Kind::query) {
        if (query_) return fail(Result::busy);
        query_ = m.sequence;
        queried_ = c.operation;
        return Result::applied;
    }
    if (k == Kind::status) {
        if (!query_ || queried_ != c.operation || m.reply != query_ ||
            m.value != static_cast<unsigned>(known->stage)) return fail(Result::conflict);
        query_ = queried_ = 0;
        return Result::applied;
    }
    auto& r = history_[used_-1];
    if (&r != known || state_ == State::ready) return fail(Result::unexpected);
    if (k == Kind::cancel && state_ == State::active) {
        cancel_ = m.sequence;
        state_ = State::cancelling;
        return Result::applied;
    }
    if (state_ == State::cancelling) {
        if (k != Kind::cancelled || m.reply != cancel_) return fail(Result::unexpected);
        r.stage = Stage::cancelled;
        state_ = State::inhibited;
        query_ = queried_ = 0;
        return Result::applied;
    }
    if (m.reply != r.submission) return fail(Result::identity);
    if (now >= c.expiry) return fail(Result::expired);
    if (k == Kind::rejected && (r.stage == Stage::submitted || r.stage == Stage::received)) {
        r.rejection = m.value;
        r.stage = Stage::rejected;
        state_ = State::ready;
    } else if (k == Kind::received && r.stage == Stage::submitted) {
        r.stage = Stage::received;
    } else if (k == Kind::accepted && r.stage == Stage::received) {
        r.stage = Stage::accepted;
    } else if (r.stage != Stage::accepted) {
        return fail(Result::unexpected);
    } else if (k == Kind::pending) {
        return Result::applied;
    } else if (k == Kind::arrival || k == Kind::open || k == Kind::transfer || k == Kind::closed) {
        auto& sample = k == Kind::arrival ? r.arrival : k == Kind::open ? r.opening :
                       k == Kind::transfer ? r.transfer : r.closure;
        if (sample) return sample->occurred == m.occurred && sample->value == m.value
                            ? Result::duplicate : fail(Result::conflict);
        if (m.occurred < r.submitted || m.occurred > now || now - m.occurred > freshness_)
            return fail(Result::stale);
        if (k == Kind::open && (!r.arrival || r.arrival->occurred > m.occurred ||
                                now - r.arrival->occurred > freshness_)) return fail(Result::unexpected);
        // Earlier validated milestones establish order, not current sensor readings.
        if (k == Kind::transfer && (!r.opening || r.opening->occurred > m.occurred))
            return fail(Result::unexpected);
        if (k == Kind::closed && (!r.transfer || r.transfer->occurred > m.occurred ||
                                  m.value != r.transfer->sequence)) return fail(Result::unexpected);
        sample = Sample{m.occurred, now, m.sequence, m.value};
    } else if (k == Kind::complete && r.closure && m.value == r.closure->sequence &&
               now - r.closure->occurred <= freshness_) {
        r.stage = Stage::completed;
        state_ = State::ready;
    } else return fail(Result::unexpected);
    return Result::applied;
}
} // namespace smartelevator::execution
