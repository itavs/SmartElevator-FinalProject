#include "execution_channel.hpp"
#include <algorithm>

namespace smartelevator::readiness {
using namespace execution;

ExecutionChannel::ExecutionChannel(Sender local, Binding binding, Millis freshness,
                                   Millis start, Millis receiveTimeout)
    : local_(local), session_(binding, freshness), clock_(start),
      lastReceive_(start), timeout_(receiveTimeout) {
    poll(start);
}

void ExecutionChannel::disconnect() {
    if (closed_) return;
    closed_ = true;
    session_.disconnect();
    used_ = 0;
    target_ = 4;
}

bool ExecutionChannel::restart(Binding next) {
    // Inspection only. A new identity cannot reopen this byte stream.
    return closed_ && session_.reconnect(next);
}

bool ExecutionChannel::poll(Millis now) {
    if (closed_) return false;
    const auto expiry = session_.activeExpiry();
    if (session_.state() == State::failed || now < clock_ ||
        now - lastReceive_ >= timeout_ || (expiry && now >= *expiry)) {
        disconnect();
        return false;
    }
    clock_ = now;
    return true;
}

std::optional<std::string> ExecutionChannel::send(const Message& message, Millis now) {
    if (!poll(now)) return {};
    auto frame = encode(message);
    if (frame) {
        const auto result = monitor_.apply(session_, local_, *frame, now);
        if (result == Result::applied || result == Result::fault) {
            if (result == Result::fault) disconnect();
            return frame;
        }
    }
    disconnect();
    return {};
}

std::optional<Result> ExecutionChannel::receive(std::string_view& bytes, Millis now) {
    if (!poll(now)) return Result::unavailable;
    // Inspect only the length prefix before passing the original intact
    // frame to Session and the shared TCP decoder. No allocation-size prefix
    // can expand the execution budget.
    while (!bytes.empty()) {
        const auto n = std::min(bytes.size(), target_ - used_);
        bytes.copy(buffer_.data() + used_, n);
        used_ += n;
        bytes.remove_prefix(n);
        if (used_ < target_) break;
        if (target_ == 4) {
            std::uint32_t length = 0;
            for (unsigned i = 0; i < 4; ++i)
                length = (length << 8) | static_cast<unsigned char>(buffer_[i]);
            if (!length || length > buffer_.size() - 4) {
                disconnect();
                return Result::malformed;
            }
            target_ += length;
            continue;
        }
        const auto remote = local_ == Sender::pc ? Sender::peer : Sender::pc;
        const auto result = monitor_.apply(session_, remote, {buffer_.data(), used_}, now);
        used_ = 0;
        target_ = 4;
        if (result == Result::applied) lastReceive_ = now;
        else if (result != Result::duplicate) disconnect();
        return result;
    }
    return {};
}
} // namespace smartelevator::readiness
