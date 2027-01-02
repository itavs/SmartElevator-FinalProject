#include "tcp_visit.hpp"

namespace smartelevator::hybrid::detail {
using K = execution::Kind;

TcpVisit::TcpVisit(transport::TcpSocket& socket, physical::Id token)
    : binding(readiness::fixture(token)), stream(socket,execution::Sender::pc,token) {
    require(stream.send({K::hello,binding,1}) && stream.expect(K::ready),
            "Execution HELLO/READY failed");
}

Acknowledgment TcpVisit::submit(const physical::Visit& v) {
    const auto ctx = context();
    if (visit || v.context.session != ctx.session || v.context.boot != ctx.boot ||
        v.context.profile != ctx.profile || v.floor != 0) {
        stream.close();
        throw Error{ErrorCode::conflict,"Expected one bound floor-zero pickup"};
    }
    visit = v;
    const execution::Command c{v.operation,v.visit,v.revision,v.floor,v.expires_ms};
    require(stream.send({K::submit,binding,2,0,c}),"Execution submission failed");
    return {v,Receipt::submitted};
}

Update TcpVisit::poll() {
    const Error stopped{ErrorCode::session_fault,"Execution stopped without confirmed status"};
    if (!visit || verified) return stopped;
    if (!received) {
        if (!stream.expect(K::received)) return stopped;
        received = true;
        return Acknowledgment{*visit,Receipt::received};
    }
    const auto rejection = stream.expect(K::rejected);
    if (!rejection || rejection->value != 1 ||
        !stream.send({K::query,binding,3,0,rejection->command})) {
        stream.close();
        return stopped;
    }
    // Session checks the status reply, original command and retained stage.
    if (!stream.expect(K::status)) return stopped;
    verified = true;
    return Error{ErrorCode::not_ready,"Visit rejected; motion DENIED"};
}
} // namespace smartelevator::hybrid::detail
