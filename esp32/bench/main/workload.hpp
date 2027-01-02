#pragma once
#include "execution_channel.hpp"

namespace smartelevator::bench {
enum class Phase { allocate, hello, ready, submit, acknowledge, deny, finished, failed };
class Workload {
public:
    static constexpr execution::Millis period = 20;
    static constexpr unsigned turns = 6;
    bool done() const { return phase == Phase::finished || phase == Phase::failed; }
    void tick(execution::Millis now);
    void fail();
    const char* report(std::string_view command);
    readiness::Monitor monitor;
private:
    static constexpr execution::Binding binding{1,1,1,1,1,1};
    readiness::ExecutionChannel pc{execution::Sender::pc,binding,100,0,250};
    readiness::ExecutionChannel peer{execution::Sender::peer,binding,100,0,250};
    physical::InhibitedAdapter adapter{{1,{{0,0},{2,80}},0,-60,200,2,100,20,10,false,true},1};
    Phase phase = Phase::allocate;
    bool allocated{}, missing{}, denied{};
    char line[384]{};
    bool exchange(bool fromPc, const execution::Message&, execution::Millis);
};
} // namespace smartelevator::bench
