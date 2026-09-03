// Port-utility gate — proves find_available_port behaves on both paths.
#include <cassert>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include "muse/port.h"

using namespace muse;

// Hold a port busy for the duration of a scope so we can test the fallback.
struct PortLock {
    int fd = -1;
    int port = -1;
    bool bind(int p) {
        fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return false;
        int yes = 1;
        ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        a.sin_port = htons(static_cast<uint16_t>(p));
        if (::bind(fd, reinterpret_cast<sockaddr*>(&a), sizeof(a)) < 0) { ::close(fd); fd=-1; return false; }
        if (::listen(fd, 8) < 0) { ::close(fd); fd=-1; return false; }
        port = p;
        return true;
    }
    ~PortLock() { if (fd >= 0) ::close(fd); }
};

static int failures = 0;
#define CHECK(c, m) do { if(!(c)){ std::cerr<<"FAIL: "<<m<<"\n"; ++failures;} \
                       else { std::cout<<"ok: "<<m<<"\n"; } } while(0)

int main() {
    // Path 1: preferred port is free -> returns preferred.
    {
        int p = find_available_port(18099);
        CHECK(p == 18099, "free preferred port returned as-is");
    }

    // Path 2: preferred port busy -> returns a DIFFERENT available port.
    {
        PortLock lock;
        bool ok = lock.bind(18099);
        CHECK(ok, "test lock bound to 18099");
        int p = find_available_port(18099);
        CHECK(p != -1, "fallback returned a port (not -1)");
        CHECK(p != 18099, "fallback port differs from the taken one");
        CHECK(p > 0 && p < 65536, "fallback port is a valid ephemeral port");

        // The fallback port must itself be bindable (truly available).
        int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        int yes = 1;
        ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        a.sin_port = htons(static_cast<uint16_t>(p));
        int b = ::bind(fd, reinterpret_cast<sockaddr*>(&a), sizeof(a));
        CHECK(b == 0, "fallback port is actually bindable");
        ::close(fd);
    }

    std::cout << "=== " << (failures ? "FAILED" : "ALL PASSED")
              << " (" << failures << " failures) ===\n";
    return failures ? 1 : 0;
}
