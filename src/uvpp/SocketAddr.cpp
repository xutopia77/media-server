
#include "include/SocketAddr.hpp"
#include <iostream>
#include <string>
#include <string.h>
#include <arpa/inet.h>
#include <netdb.h>
#include "appKernel.h"
namespace uv{

SocketAddr::SocketAddr(const std::string &&_ip, unsigned short _port, IPV _ipv) :
    ip(_ip), port(_port), ipv(_ipv) {
    if (ipv == Ipv6) {
        ::uv_ip6_addr(ip.c_str(), port, &ipv6_);
    }
    else {
        ::uv_ip4_addr(ip.c_str(), port, &ipv4_);
    }
}

SocketAddr::SocketAddr(const std::string &ip, unsigned short port, IPV ipv) :
    SocketAddr(std::move(ip), port, ipv) {}

SocketAddr::SocketAddr(const sockaddr *addr, IPV ipv) : ipv(ipv) {
    if (ipv == Ipv4) {
        ipv4_ = *(reinterpret_cast<const sockaddr_in *>(addr));
    }
    else {
        ipv6_ = *(reinterpret_cast<const sockaddr_in6 *>(addr));
    }
    port = GetIpAndPort((const sockaddr_storage *)(addr), ip, ipv);
}

const sockaddr *SocketAddr::Addr() {
    if (ipv == Ipv6) {
        ::uv_ip6_addr(ip.c_str(), port, &ipv6_);
    }
    else {
        ::uv_ip4_addr(ip.c_str(), port, &ipv4_);
    }
    return (ipv == Ipv6) ? reinterpret_cast<const sockaddr *>(&ipv6_) : reinterpret_cast<const sockaddr *>(&ipv4_);
}

void SocketAddr::toStr(std::string &str) {
    str = ip + ":" + std::to_string(port);
}

SocketAddr::IPV SocketAddr::Ipv() {
    return ipv;
}

void SocketAddr::AddrToStr(uv_tcp_t* client, SocketAddr& _out, IPV ipv)
{
    struct sockaddr_storage addr;
    int len = sizeof(struct sockaddr_storage);
    ::uv_tcp_getpeername(client, (struct sockaddr *)&addr, &len);

    std::string addrStr;
    uint16_t port = GetIpAndPort(&addr, addrStr, ipv);
    // addrStr += ":" + std::to_string(port);
    _out.port = port;
    _out.ip = addrStr;
    _out.ipv = ipv;
}

bool SocketAddr::ResolveHost(const std::string &host, unsigned short port,
                             SocketAddr& out, IPV ipv)
{
    addrinfo hints;
    ::memset(&hints, 0, sizeof(hints));
    hints.ai_family = (Ipv6 == ipv) ? AF_INET6 : AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo *res = nullptr;
    if (0 != ::getaddrinfo(host.c_str(), nullptr, &hints, &res) || nullptr == res) {
        return false;
    }

    char ipbuf[64] = {0};
    bool ok = false;
    for (addrinfo *ai = res; ai != nullptr; ai = ai->ai_next) {
        if (AF_INET == ai->ai_family) {
            ::inet_ntop(AF_INET, &((struct sockaddr_in *)ai->ai_addr)->sin_addr, ipbuf, sizeof(ipbuf));
            ok = true;
            break;
        }
        else if (AF_INET6 == ai->ai_family) {
            ::inet_ntop(AF_INET6, &((struct sockaddr_in6 *)ai->ai_addr)->sin6_addr, ipbuf, sizeof(ipbuf));
            ok = true;
            break;
        }
    }
    ::freeaddrinfo(res);
    if (!ok) {
        return false;
    }

    out = SocketAddr(std::string(ipbuf), port, ipv);
    return true;
}

uint16_t SocketAddr::GetIpAndPort(const sockaddr_storage* addr, std::string& out, IPV ipv)
{
    auto inet = (Ipv6 == ipv) ? AF_INET6 : AF_INET;
    if (Ipv6 == ipv)
    {
        char ip[64];
        struct sockaddr_in6* addr6 = (struct sockaddr_in6 *)addr;
        //低版本windows可能找不到inet_ntop函数。
#if    _MSC_VER
        DWORD size = sizeof(ip);
        WSAAddressToString((LPSOCKADDR)addr6, sizeof(sockaddr_in6), NULL, ip, &size);
        out = std::string(ip);
        auto index = out.rfind(":");
        if (index >= 0)
        {
            out.resize(index);
        }
        return (_x_htons(addr6->sin6_port));
#else
        std::string str(inet_ntop(inet, (void *)&(addr6->sin6_addr), ip, 64));
        out.swap(str);
        return(_x_htons(addr6->sin6_port));
#endif
    }
    else
    {
        struct sockaddr_in *addr4 = (struct sockaddr_in *)addr;
        std::string str(inet_ntoa(addr4->sin_addr));
        out.swap(str);
        return _x_htons(addr4->sin_port);
    }
}


}