#include "ClientSession.hpp"
#include "MetricsCollector.hpp"
#include "protocol.hpp"

#include <arpa/inet.h>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace {

void printUsage(const char *argv0)
{
    std::cerr << "Usage: " << argv0 << " [--listen HOST] [--port PORT] [--enable-shell]\n";
}

} // namespace

int main(int argc, char **argv)
{
    std::string host = "0.0.0.0";
    int port = sysmon::protocol::kDefaultPort;
    bool shell = false;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--help" || a == "-h") {
            printUsage(argv[0]);
            return 0;
        }
        if (a == "--listen" && i + 1 < argc) {
            host = argv[++i];
        } else if (a == "--port" && i + 1 < argc) {
            port = std::atoi(argv[++i]);
        } else if (a == "--enable-shell") {
            shell = true;
        } else {
            printUsage(argv[0]);
            return 1;
        }
    }

    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        std::perror("socket");
        return 1;
    }
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
        std::cerr << "bad --listen address\n";
        return 1;
    }

    if (bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0) {
        std::perror("bind");
        return 1;
    }
    if (listen(fd, 16) != 0) {
        std::perror("listen");
        return 1;
    }

    auto metrics = std::make_shared<sysmon::MetricsCollector>();

    std::cerr << "sysmon-server listening on " << host << ":" << port
              << (shell ? " (shell enabled)" : "") << "\n";

    while (true) {
        sockaddr_in cli{};
        socklen_t clen = sizeof(cli);
        const int cfd = accept(fd, reinterpret_cast<sockaddr *>(&cli), &clen);
        if (cfd < 0) {
            std::perror("accept");
            continue;
        }
        std::thread([cfd, shell, metrics] {
            sysmon::ClientSession session(cfd, shell, metrics);
            session.run();
        }).detach();
    }
}
