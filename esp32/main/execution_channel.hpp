#pragma once
#include "readiness_metrics.hpp"

namespace smartelevator::readiness {

// Single communication owner. One call consumes at most one execution frame.
// No socket, controller, recovery command or physical output is owned here.
class ExecutionChannel {
public:
    using Millis = execution::Millis;
    using Sender = execution::Sender;
    using Result = execution::Result;
    ExecutionChannel(Sender local, execution::Binding binding, Millis freshness,
                     Millis start, Millis receiveTimeout);
    ExecutionChannel(const ExecutionChannel&) = delete;
    ExecutionChannel& operator=(const ExecutionChannel&) = delete;

    // The caller must disconnect on failed delivery. Never retransmit internally.
    std::optional<std::string> send(const execution::Message&, Millis now);
    // Empty result means incomplete. The caller retains any unconsumed suffix.
    std::optional<Result> receive(std::string_view& bytes, Millis now);
    bool poll(Millis now);
    void disconnect();
    bool restart(execution::Binding next);
    const execution::Session& session() const { return session_; }
    const Metrics& metrics() const { return monitor_.metrics(); }

private:
    Sender local_;
    execution::Session session_;
    Monitor monitor_;
    Millis clock_, lastReceive_, timeout_;
    std::array<char, execution::max_frame_bytes> buffer_{};
    std::size_t used_{}, target_{4};
    bool closed_{};
};
} // namespace smartelevator::readiness
