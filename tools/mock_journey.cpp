#include "smartelevator/mock_hardware.hpp"
#include <iostream>

int main(int argc, char** argv) {
    using namespace smartelevator::physical::mock;
    if (argc != 3 || (std::string(argv[2]) != "normal" && std::string(argv[2]) != "emergency")) {
        std::cerr << "Usage: mock_journey PROFILE normal|emergency\n";
        return 2;
    }
    try {
        std::cout << demonstrate(loadMock(argv[1]), std::string(argv[2]) == "emergency");
        return std::cout ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "Mock scenario rejected or incomplete: " << e.what() << '\n';
        return 1;
    }
}
