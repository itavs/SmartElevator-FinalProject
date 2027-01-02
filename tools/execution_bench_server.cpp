#include "tcp_visit.hpp"
#include <charconv>
#include <iostream>

using namespace smartelevator;
using namespace smartelevator::hybrid::detail;

unsigned number(std::string_view s, unsigned maximum) {
    unsigned n{};
    auto end = s.data()+s.size();
    auto r = std::from_chars(s.data(),end,n);
    require(r.ec == std::errc{} && r.ptr == end && n && n <= maximum,"Invalid bench parameter");
    return n;
}

int main(int argc, char** argv) {
    try {
        const bool lan = argc == 5 && std::string_view(argv[3]) == "--bind-private";
        require(argc == 1 || argc == 3 || lan,
                "Usage: execution_bench_server [PORT SESSION [--bind-private RFC1918]]");
        auto port = argc == 1 ? 3334u : number(argv[1],65535);
        auto session = argc == 1 ? 1u : number(argv[2],2147483647);
        const std::string ip = lan ? argv[4] : "127.0.0.1";
        require(!lan || transport::privateIpv4(ip),"Private IPv4 required");
        auto listener = take(transport::TcpListener::open(static_cast<std::uint16_t>(port),ip,lan));
        std::cout << "Execution only, motion DENIED. Listening on " << ip << ':' << port << std::endl;
        auto socket = take(listener.accept(60000));
        listener.close();
        TcpVisit bench(socket,session);
        VisitPort& portApi = bench;
        const physical::Visit visit{portApi.context(),1,1,1,0,15000};
        portApi.submit(visit);
        const auto ack = portApi.poll();
        require(std::holds_alternative<Acknowledgment>(ack),"Missing receipt");
        std::cout << "READY, visit 1 received" << std::endl;
        auto result = portApi.poll();
        require(std::holds_alternative<Error>(result) && bench.verifiedRejection(),
                "Missing rejection or status");
        std::cout << "REJECTED, status confirmed; sensors UNKNOWN; motion DENIED\n";
        return 0;
    } catch (const Error& e) { std::cerr << e.message << '\n'; }
      catch (...) { std::cerr << "Execution bench stopped\n"; }
    return 1;
}
