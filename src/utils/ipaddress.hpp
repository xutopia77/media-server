#ifndef IP_ADDRESS_HPP
#define IP_ADDRESS_HPP
#include <string>
#include <stdint.h>
#include <stddef.h>
#include <cstring>
#include "appKernel.h"

#ifdef WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

inline std::string get_ip_str(const struct sockaddr *sa, uint16_t& port) {
    #if _X_TMP_FOR_LINUX_COMPILE_
    #define socklen_t int
    #endif
    const socklen_t maxlen = 64;
    char s[maxlen];

    std::memset(s, 0, maxlen);
    switch(sa->sa_family) {
        case AF_INET:
            inet_ntop(AF_INET, &(((struct sockaddr_in *)sa)->sin_addr),
                    s, maxlen);
            port = ((struct sockaddr_in *)sa)->sin_port;
            break;

        case AF_INET6:
            inet_ntop(AF_INET6, &(((struct sockaddr_in6 *)sa)->sin6_addr),
                    s, maxlen);
            port = ((struct sockaddr_in *)sa)->sin_port;
            break;
    }

    return std::string(s);
}

// Fill a sockaddr_in from "ip:port". Note: `port` must already be in
// network byte order (callers pass htons()ed values), same as the
// media-client counterpart GetIpv4Sockaddr.
inline void get_ipv4_sockaddr(const std::string& ip, uint16_t port, struct sockaddr* addr) {
    struct sockaddr_in* sa = (struct sockaddr_in*)addr;

    inet_pton(AF_INET, ip.c_str(), &(sa->sin_addr));
    sa->sin_port = port;
    sa->sin_family = AF_INET;
    return;
}

#endif