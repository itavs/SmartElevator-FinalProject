#include "execution_channel.hpp"
#include <iostream>
#include <stdexcept>

namespace smartelevator::readiness {
std::int64_t nowUs() { return 0; } // Host clock. No timing claims.
}

using namespace smartelevator::execution;
using Channel = smartelevator::readiness::ExecutionChannel;
using K = Kind;
constexpr Binding b{1,2,3,4,5,6};
constexpr Command c{1,1,1,0,50};

void check(bool ok) {
    if (!ok) throw std::runtime_error("Execution channel check failed");
}

void deliver(Channel& to, const std::string& frame, Millis now, Result expected = Result::applied) {
    std::string_view bytes(frame);
    check(to.receive(bytes, now) == expected && bytes.empty());
}

struct Pair {
    Channel pc{Sender::pc,b,10,0,20}, peer{Sender::peer,b,10,0,20};
    Pair() {
        const auto hello = pc.send({K::hello,b,1},0).value();
        for (std::size_t i = 0; i < hello.size(); ++i) {
            std::string_view byte(hello.data()+i,1);
            auto result = peer.receive(byte,1);
            check(byte.empty() && (i+1 == hello.size() ? result == Result::applied : !result));
        }
        deliver(pc,peer.send({K::ready,b,1,1,{},0,synthetic_capability},1).value(),2);
        deliver(peer,pc.send({K::submit,b,2,0,c},2).value(),3);
    }
};

int main() {
    Pair a;
    auto received = a.peer.send({K::received,b,2,2,c},3).value();
    auto accepted = a.peer.send({K::accepted,b,3,2,c},3).value();
    auto batch = received + accepted;
    std::string_view bytes(batch);
    check(a.pc.receive(bytes,4) == Result::applied && bytes == accepted);
    check(a.pc.session().find(1)->stage == Stage::received);
    check(a.pc.receive(bytes,4) == Result::applied && bytes.empty());
    deliver(a.pc,accepted,4,Result::duplicate);
    check(a.pc.metrics().duplicates == 1 && a.pc.session().find(1)->stage == Stage::accepted);
    auto evidence = [&](Kind k,Id seq,Millis at,Id value) {
        deliver(a.pc,a.peer.send({k,b,seq,2,c,at,value},seq+1).value(),seq+2);
    };
    evidence(K::arrival,4,5,7);
    evidence(K::open,5,6,1);
    evidence(K::transfer,6,7,1);
    evidence(K::closed,7,8,6);
    check(a.pc.session().find(1)->stage == Stage::accepted);
    evidence(K::complete,8,0,7);
    for (auto* end : {&a.pc,&a.peer}) {
        auto r = end->session().find(1);
        check(end->session().size() == 1 && r->stage == Stage::completed);
        check(r->closure->occurred == 8 && r->closure->received == (end == &a.pc ? 9u : 8u));
    }

    Pair lost;
    deliver(lost.pc,received,4);
    deliver(lost.pc,received,23,Result::duplicate);
    check(!lost.pc.poll(24) && lost.pc.session().state() == State::failed);
    check(!lost.pc.restart(b) && lost.pc.restart({1,3,4,4,5,6}));
    check(lost.pc.session().state() == State::inhibited && !lost.pc.poll(25));
    check(!lost.pc.send({K::submit,b,2,0,c},25));
    check(lost.pc.session().find(1)->stage == Stage::received);

    Pair partial;
    std::string_view prefix(received.data(),5);
    check(!partial.pc.receive(prefix,21) && !partial.pc.poll(22));
    partial.peer.disconnect();
    check(!partial.peer.send({K::received,b,2,2,c},4));
    check(partial.peer.session().find(1)->stage == Stage::submitted);

    Pair expiry;
    for (Id i=2; i<=4; ++i)
        deliver(expiry.pc,encode({K::link,b,i}).value(),i*10-5);
    check(expiry.pc.poll(49) && !expiry.pc.poll(50));

    auto reject = [](const std::string& wire,Result expected) {
        Pair p;
        deliver(p.pc,wire,4,expected);
        check(p.pc.session().state() == State::failed && p.pc.session().find(1)->stage == Stage::submitted);
    };
    reject(std::string(4,'\0'),Result::malformed);
    reject(std::string("\0\0\1\x7d",4),Result::malformed);
    reject(std::string("\0\0\0\2{}",6),Result::malformed);
    reject(encode({K::received,{1,2,4,4,5,6},2,2,c}).value(),Result::identity);
    reject(encode({K::received,b,2,1,c}).value(),Result::identity);
    reject(encode({K::complete,b,2,2,c,0,7}).value(),Result::unexpected);
    reject(encode({K::host_link,b,3}).value(),Result::identity);
    reject(encode({K::fault,b,2,0,{},3,1}).value(),Result::fault);
    received.back() ^= 1;
    reject(received,Result::malformed);
    std::cout << "Execution stream checks passed\n";
}
