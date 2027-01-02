#include "tcp_visit.hpp"
#include <future>
#include <iostream>
#include <stdexcept>

using namespace smartelevator;
using namespace hybrid::detail;
using namespace readiness;
using transport::TcpSocket;
using K = execution::Kind;

namespace {
constexpr auto token = 23;
const auto b = fixture(token);
void check(bool ok) { if (!ok) throw std::runtime_error("Execution TCP check failed"); }
unsigned calls{};
bool denial(physical::Visit v) {
    ++calls;
    return correlated(v,{{1,token,1},1,1,1,0,15000}) && denyVisit(v);
}

template<class Client,class Server>
void loop(Client client,Server server) {
    auto listener = take(transport::TcpListener::open());
    const auto port = listener.port();
    auto peer = std::async(std::launch::async,[=] {
        auto socket = take(TcpSocket::connect("127.0.0.1",port));
        client(socket);
    });
    auto socket = take(listener.accept());
    listener.close();
    server(socket);
    socket.close();
    peer.get();
}

void peerOk(TcpSocket& socket) {
    check(!std::holds_alternative<Error>(serveExecution(socket,token,denial)));
}
void peerFails(TcpSocket& socket) {
    check(std::holds_alternative<Error>(serveExecution(socket,token,denial)));
}
void exercise(TcpSocket& socket,bool normal) {
    TcpVisit pc(socket,token);
    VisitPort& port = pc;
    physical::Visit v{port.context(),1,1,1,0,15000};
    check(port.submit(v).stage == Receipt::submitted);
    auto ack = std::get<Acknowledgment>(port.poll());
    check(correlated(ack.visit,v) && ack.stage == Receipt::received);
    auto result = std::get<Error>(port.poll());
    check(pc.verifiedRejection() == normal);
    check(result.code == (normal ? ErrorCode::not_ready : ErrorCode::session_fault));
    auto r = pc.ledger().find(1);
    check(r && !r->arrival && !r->transfer && !r->closure && pc.ledger().size()==1);
    if (normal) check(r->stage == execution::Stage::rejected && !pc.ledger().awaitingStatus());
    port.interrupt(0);
    check(!pc.inspectRestart(token) && pc.inspectRestart(token+1));
    check(pc.ledger().state() == execution::State::inhibited && pc.ledger().size()==1);
    check(std::holds_alternative<Error>(port.poll()));
}
} // namespace

int main() {
    loop(peerOk,[](auto& s){ exercise(s,true); });
    check(calls == 1);
    loop(peerOk,[](auto& s) {
        Stream pc(s,execution::Sender::pc,token);
        check(pc.send({K::hello,b,1}) && pc.expect(K::ready));
        execution::Command c{1,1,1,0,15000};
        execution::Message submit{K::submit,b,2,0,c};
        check(pc.send(submit));
        take(s.send(execution::encode(submit).value()));
        check(pc.expect(K::received) && pc.expect(K::rejected));
        check(pc.send({K::query,b,3,0,c}) && pc.expect(K::status));
    });
    check(calls == 2);
    for (bool wrong : {false,true}) {
        loop([=](auto& s) {
            Stream peer(s,execution::Sender::peer,token);
            check(peer.expect(K::hello) && peer.send({K::ready,b,1,1,{},0,1}));
            auto c = peer.expect(K::submit).value().command;
            check(peer.send({K::received,b,2,2,c}));
            if (!wrong) return; // EOF after receipt.
            check(peer.send({K::rejected,b,3,2,c,0,1}) && peer.expect(K::query));
            take(s.send(execution::encode({K::status,b,4,3,c,0,3}).value())); // false acceptance
        },[](auto& s){ exercise(s,false); });
    }
    loop(peerFails,[](auto& s){ take(s.send(execution::encode({K::hello,fixture(24),1}).value())); });
    loop(peerFails,[](auto& s){ take(s.send(std::string("\0\0\1\x7d",4))); });
    loop(peerFails,[](auto& s){ take(s.send(std::string("\0\0\0\2{}",6))); });
    // A silent peer cannot leave a session waiting indefinitely.
    loop(peerFails,[](auto& s) {
        check(std::holds_alternative<Error>(s.receive(8000)));
    });
    check(calls == 2);
    std::cout << "Inhibited TCP bench passed\n";
}
