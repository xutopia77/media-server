#pragma once
// Pick a free base port for this test process.
//
// The suite previously used fixed ports and kept failing with bind
// EADDRINUSE when a transient holder (IDE, another session, another test
// run) owned the port; kernel-sampled windows remove that dependency.
// The sampled decade window [base, base+9] is verified by binding every
// port in it, and claimed windows are shared across translation units
// (inline function static, single instance) so test_http.cpp and
// test_tcp.cpp never get overlapping ports.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace test_util {

inline int FreePortBase() {
    static int claimed_min = 0;
    static int claimed_max = -1;  // empty until first claim
    for (int attempt = 0; attempt < 50; ++attempt) {
        int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) {
            break;
        }
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        bool sampled = false;
        int base = 0;
        if (::bind(fd, (sockaddr*)&a, sizeof(a)) == 0) {
            socklen_t len = sizeof(a);
            if (::getsockname(fd, (sockaddr*)&a, &len) == 0) {
                base = ntohs(a.sin_port) / 10 * 10;  // align down to a decade
                sampled = true;
            }
        }
        ::close(fd);
        if (!sampled) {
            continue;
        }
        // reject ports that are too low or overlap an already claimed window
        if (base <= 8 || (base <= claimed_max + 9 && base + 9 >= claimed_min - 9)) {
            continue;
        }
        bool all_free = true;
        for (int p = base; p <= base + 9 && all_free; ++p) {
            int vfd = ::socket(AF_INET, SOCK_STREAM, 0);
            if (vfd < 0) {
                all_free = false;
                break;
            }
            sockaddr_in v{};
            v.sin_family = AF_INET;
            v.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            v.sin_port = htons((unsigned short)p);
            if (::bind(vfd, (sockaddr*)&v, sizeof(v)) != 0) {
                all_free = false;
            }
            ::close(vfd);
        }
        if (all_free) {
            claimed_min = base;
            claimed_max = base + 9;
            return base;
        }
    }
    // fallback: legacy pid-derived base
    return 18000 + (::getpid() % 1000) * 10;
}

}  // namespace test_util
