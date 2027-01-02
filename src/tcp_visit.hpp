#pragma once
#include "hybrid_execution.hpp"
#include "execution_tcp.hpp"

namespace smartelevator::hybrid::detail {
// Single pickup fixture on a dedicated PC bench thread, never a simulator clock.
class TcpVisit final : public VisitPort {
public:
    TcpVisit(transport::TcpSocket& socket, physical::Id token);
    physical::Context context() const override { return {binding.boot,binding.session,binding.profile}; }
    Acknowledgment submit(const physical::Visit&) override;
    Update poll() override;
    void interrupt(double) override { stream.close(); }
    bool verifiedRejection() const { return verified; }
    const execution::Session& ledger() const { return stream.ledger(); }
    bool inspectRestart(physical::Id next) { return stream.inspectRestart(next); }
private:
    execution::Binding binding;
    readiness::Stream stream;
    std::optional<physical::Visit> visit;
    bool received{}, verified{};
};
} // namespace smartelevator::hybrid::detail
