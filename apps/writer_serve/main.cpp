// writer_serve — a tiny static server for the emitted Clean Writer page.
//
// Serves dist/index.html (the transpiled standalone app) over HTTP/1.1 on an
// available port: tries a preferred port, falls back to a random free one via
// muse::find_available_port. Zero dependencies, POSIX sockets.
//
//   ./build/writer_serve [preferred_port]   (default 8080)
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "muse/port.h"

static std::string read_file(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return "";
    std::ostringstream o;
    o << f.rdbuf();
    return o.str();
}

static void serve_one(int cfd, const std::string& body) {
    char buf[4096];
    // Best-effort read of the request; we ignore its contents (static site).
    ssize_t n = ::recv(cfd, buf, sizeof(buf), 0);
    if (n <= 0) { ::close(cfd); return; }

    std::ostringstream o;
    o << "HTTP/1.1 200 OK\r\n"
      << "Content-Type: text/html; charset=utf-8\r\n"
      << "Content-Length: " << body.size() << "\r\n"
      << "Cache-Control: no-store\r\n"
      << "Connection: close\r\n\r\n";
    o << body;
    std::string resp = o.str();
    ::send(cfd, resp.data(), resp.size(), 0);
    ::close(cfd);
}

int main(int argc, char** argv) {
    int preferred = 8080;
    if (argc > 1) preferred = std::atoi(argv[1]);

    std::string body = read_file("dist/index.html");
    if (body.empty()) {
        std::cerr << "writer_serve: dist/index.html not found — run scripts/build.sh first\n";
        return 1;
    }

    int port = muse::find_available_port(preferred);
    if (port < 0) {
        std::cerr << "writer_serve: no available port\n";
        return 1;
    }
    bool fell_back = (port != preferred);

    int sfd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (sfd < 0) { perror("socket"); return 1; }
    int yes = 1;
    ::setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (::bind(sfd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        perror("bind"); ::close(sfd); return 1;
    }
    if (::listen(sfd, 64) < 0) { perror("listen"); ::close(sfd); return 1; }

    std::cout << "Clean Writer on http://localhost:" << port
              << (fell_back ? " (preferred " + std::to_string(preferred) + " was taken)" : "")
              << std::endl;
    std::cout << "Ctrl-C to stop" << std::endl;

    // Single-threaded: serve requests serially. Fine for a local preview.
    while (true) {
        sockaddr_in cli{};
        socklen_t len = sizeof(cli);
        int cfd = ::accept(sfd, reinterpret_cast<sockaddr*>(&cli), &len);
        if (cfd < 0) {
            if (errno == EINTR) continue;
            perror("accept");
            break;
        }
        serve_one(cfd, body);
    }
    ::close(sfd);
    return 0;
}
