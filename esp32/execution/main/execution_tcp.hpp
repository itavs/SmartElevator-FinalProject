#pragma once
#include "execution_channel.hpp"
#include "smartelevator/tcp_transport.hpp"
#include <chrono>

namespace smartelevator::readiness {
namespace wire = execution;
inline wire::Binding fixture(wire::Id session) { return {1,session,1,1,1,1}; }

// Bench communication owner only. Neither direction can apply service evidence.
class Stream {
public:
    Stream(transport::TcpSocket& socket, wire::Sender local, wire::Id session)
        : socket_(socket), remote_(local == wire::Sender::pc ? wire::Sender::peer : wire::Sender::pc),
          channel_(local,fixture(session),100,0,timeout) {}
    ~Stream() { close(); }
    void close() { channel_.disconnect(); socket_.close(); }
    bool send(const wire::Message&);
    std::optional<wire::Message> expect(wire::Kind);
    const wire::Session& ledger() const { return channel_.session(); }
    const Metrics& metrics() const { return channel_.metrics(); }
    bool inspectRestart(wire::Id next) { return channel_.restart(fixture(next)); }
private:
    using Clock = std::chrono::steady_clock;
    static constexpr unsigned timeout = 5000;
    const Clock::time_point start_ = Clock::now();
    transport::TcpSocket& socket_;
    wire::Sender remote_;
    ExecutionChannel channel_;
    std::array<char,wire::max_frame_bytes> buffer_{};
    std::string_view unread_;
    wire::Millis now() const;
};

using DenyVisit = bool (*)(physical::Visit);
bool denyVisit(physical::Visit);
Result<void> serveExecution(transport::TcpSocket&, wire::Id session, DenyVisit);
#ifdef ESP_PLATFORM
Result<void> runExecutionPeer(transport::TcpSocket&);
#endif
} // namespace smartelevator::readiness
