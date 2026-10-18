
#ifndef _SOCKET_ADDR_HPP
#define _SOCKET_ADDR_HPP

#include <cstdint>
#include <string>
#include <memory>
#include <uv.h>

namespace uv {

class SocketAddr {
public:
    enum IPV { Ipv4 = 0, Ipv6 } ipv;
    std::string ip;
    unsigned short port = 0;

    SocketAddr(const std::string &&ip, unsigned short port, IPV ipv = Ipv4);
    SocketAddr(const std::string &ip, unsigned short port, IPV ipv = Ipv4);
    SocketAddr(const sockaddr *addr, IPV ipv = Ipv4);
    SocketAddr() = default;

    const sockaddr *Addr();
    void toStr(std::string &str);
    std::string to_string() { return std::string(ip + ":" + std::to_string(port)); }
    std::string toStr() { return this->to_string(); }

    IPV Ipv();

    static void AddrToStr(uv_tcp_t *client, SocketAddr& _out, IPV ipv = Ipv4);
    static uint16_t GetIpAndPort(const sockaddr_storage *addr, std::string &out, IPV ipv = Ipv4);

    // Synchronous DNS resolution (blocks the caller). Resolves `host` to the
    // first address of the requested family and fills `out` with ip:port.
    // Pass-through for literal IP strings. Returns false on failure.
    static bool ResolveHost(const std::string &host, unsigned short port,
                            SocketAddr& out, IPV ipv = Ipv4);

    std::string getIp() { return ip; }
    uint16_t getPort() { return port; }

private:
    // const IPV ipv_;
    sockaddr_in ipv4_;
    sockaddr_in6 ipv6_;
};

} // namespace uv
#endif
