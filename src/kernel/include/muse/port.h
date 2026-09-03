// Port utility — find a listening port on localhost.
//
// find_available_port(preferred):
//   1. Try to bind `preferred`. If it's free, that's the port.
//   2. If it's taken (EADDRINUSE), ask the OS for any free port (bind 0) —
//      which assigns a random available one.
//   3. Returns the port actually bound, or -1 on hard failure.
//
// The probe socket is closed before returning — this only *checks* availability.
// Caller binds for real afterwards. Self-contained, POSIX, zero deps.
#ifndef MUSE_PORT_H
#define MUSE_PORT_H

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>

namespace muse {

inline int find_available_port(int preferred) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    // SO_REUSEADDR so the port is bindable again immediately after we close.
    int yes = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    addr.sin_port = htons(static_cast<uint16_t>(preferred));
    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) {
        // Preferred is free — report it and release the probe.
        ::close(fd);
        return preferred;
    }
    if (errno != EADDRINUSE) {
        ::close(fd);
        return -1;
    }

    // Preferred taken — fall back to any available port.
    addr.sin_port = htons(0);
    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        ::close(fd);
        return -1;
    }
    sockaddr_in got{};
    socklen_t glen = sizeof(got);
    if (::getsockname(fd, reinterpret_cast<sockaddr*>(&got), &glen) < 0) {
        ::close(fd);
        return -1;
    }
    int port = ntohs(got.sin_port);
    ::close(fd);
    return port;
}

} // namespace muse
#endif // MUSE_PORT_H
