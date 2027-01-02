#include "execution_tcp.hpp"

namespace smartelevator::readiness {
#ifndef ESP_PLATFORM
std::int64_t nowUs() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
#endif

wire::Millis Stream::now() const {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start_).count();
}

bool Stream::send(const wire::Message& m) {
    auto bytes = channel_.send(m,now());
    if (bytes && !std::holds_alternative<Error>(socket_.send(*bytes,timeout))) return true;
    close();
    return false;
}

std::optional<wire::Message> Stream::expect(wire::Kind expected) {
    const auto deadline = now() + timeout;
    // Bound both partial reads and duplicate traffic. Never resend a command.
    for (unsigned turns=0; turns<wire::max_frame_bytes*2; ++turns) {
        const auto t = now();
        if (t >= deadline || !channel_.poll(t)) break;
        if (unread_.empty()) {
            auto n = socket_.readSome(buffer_.data(),buffer_.size(),static_cast<unsigned>(deadline-t));
            if (std::holds_alternative<Error>(n)) break;
            unread_ = {buffer_.data(),std::get<std::size_t>(n)};
        }
        const auto result = channel_.receive(unread_,now());
        if (!result || *result == wire::Result::duplicate) continue;
        if (*result != wire::Result::applied) break;
        const auto& m = ledger().lastApplied(remote_);
        if (m.kind == expected) return m;
        break;
    }
    close();
    return {};
}

bool denyVisit(physical::Visit visit) {
    static_assert(!physical::Decision::outputsEnabled);
    physical::InhibitedAdapter adapter({1,{{0,0},{2,80}},0,-60,200,2,100,20,10,false,true},1);
    const auto decision = adapter.process(0,{},visit);
    return decision.block == physical::Block::deniedCommand &&
           decision.controller.after == physical::State::fault;
}

Result<void> serveExecution(transport::TcpSocket& socket, wire::Id session, DenyVisit deny) {
    using K = wire::Kind;
    Stream peer(socket,wire::Sender::peer,session);
    const auto b = fixture(session);
    const Error failure{ErrorCode::session_fault,"Execution bench stopped; motion DENIED"};
    const auto hello = peer.expect(K::hello);
    if (!hello || !peer.send({K::ready,b,1,hello->sequence,{},0,wire::synthetic_capability})) return failure;
    const auto submit = peer.expect(K::submit);
    if (!submit) return failure;
    const auto& c = submit->command;
    if (!peer.send({K::received,b,2,submit->sequence,c})) return failure;
    const physical::Visit visit{{b.boot,b.session,b.profile},c.operation,c.visit,c.revision,c.floor,c.expiry};
    if (!deny || !deny(visit) || !peer.send({K::rejected,b,3,submit->sequence,c,0,1})) return failure;
    const auto query = peer.expect(K::query);
    const auto* record = peer.ledger().find(c.operation);
    if (!query || !record || record->stage != wire::Stage::rejected ||
        !peer.send({K::status,b,4,query->sequence,c,0,static_cast<wire::Id>(record->stage)})) return failure;
    return std::monostate{};
}
} // namespace smartelevator::readiness
