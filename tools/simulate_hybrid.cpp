#include "smartelevator/config.hpp"
#include "smartelevator/hybrid_run.hpp"
#include "smartelevator/request_csv.hpp"
#include <iostream>
#include <stdexcept>

using namespace smartelevator;
namespace {
template<class T> T checked(Result<T> value) {
    if (auto* err = std::get_if<Error>(&value)) throw std::runtime_error(err->message);
    return std::get<T>(std::move(value));
}
} // namespace
int main(int argc, char** argv) try {
    if ((argc != 6 && argc != 7) || (argc == 7 && std::string(argv[6]) != "--trace") ||
        (std::string(argv[4]) != "etd" && std::string(argv[4]) != "nearest") ||
        (std::string(argv[5]) != "normal" && std::string(argv[5]) != "emergency")) {
        std::cerr << "simulate_hybrid CONFIG MOCK CSV etd|nearest normal|emergency [--trace]\n";
        return 1;
    }
    const auto cfg = checked<SimulationConfig>(loadConfig(argv[1]));
    const auto profile = physical::mock::loadMock(argv[2]);
    const auto rows = checked<std::vector<Request>>(loadRequestCsv(argv[3], cfg, 256, 256));
    const auto policy = std::string(argv[4]) == "etd" ? AllocationPolicy::estimated_destination :
                                                      AllocationPolicy::nearest_source;
    const auto script = std::string(argv[5]) == "normal" ? hybrid::Script::normal : hybrid::Script::emergency;
    const auto report = checked<hybrid::Report>(hybrid::run(cfg, profile, rows, policy, script));
    std::cout << hybrid::describe(report, cfg, profile, policy, argc == 7);
    return report.complete ? 0 : 2;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
