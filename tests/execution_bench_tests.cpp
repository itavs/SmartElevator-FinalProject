#include "workload.hpp"
#include <stdexcept>
#include <string>

namespace smartelevator::readiness {
std::int64_t nowUs() { return 0; }
}

using smartelevator::bench::Workload;
void check(bool ok) {
    if (!ok) throw std::runtime_error("Inhibited bench contract failed");
}

int main() {
    Workload run;
    for (unsigned i=0; i<Workload::turns; ++i) {
        check(!run.done());
        run.tick(i*Workload::period);
    }
    check(run.done());
    const std::string status = run.report("SESSION");
    check(status.find("run=finished allocation=Fixture1->A operation=rejected history=1/8") != status.npos);
    check(status.find("sensors=UNKNOWN motion=DENIED") != status.npos);
    const std::string faults = run.report("FAULTS");
    check(faults.find("failed=0 missing_driver=1 denied_command=1 blocks=6 trips=6 session_errors=0") == 0);
    check(std::string_view(run.report("METRICS")) == "Resources unavailable");
    check(std::string_view(run.report("HELP")) == "HELP METRICS SESSION FAULTS");
    for (auto cmd : {"START","REPLAY","RECOVER","SERVO INIT","METRICS extra",""})
        check(std::string_view(run.report(cmd)).find("ERROR") == 0);
    run.tick(1000);
    check(status == run.report("SESSION") && faults == run.report("FAULTS"));

    Workload interrupted;
    for (unsigned i=0; i<5; ++i) interrupted.tick(i*Workload::period);
    interrupted.tick(400);
    check(interrupted.done());
    const std::string failed = interrupted.report("SESSION");
    check(failed.find("run=failed allocation=Fixture1->A operation=unconfirmed history=1/8") != failed.npos);
    interrupted.tick(401);
    check(failed == interrupted.report("SESSION"));
    check(std::string_view(interrupted.report("FAULTS")).find("failed=1") == 0);
}
