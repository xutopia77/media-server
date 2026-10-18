
#ifndef _UTILS_H
#define _UTILS_H

#include "appKernel.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#ifdef __linux__
#include <ifaddrs.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#endif
#include <sstream>
#include <string>
#include <vector>
#include "MsTypedef.h"

#ifdef __linux__

struct MachineAddr {
    struct Addr {
    public:
        std::string ip;
        std::string name;
        std::string broadcast;
        std::string netmask;
    };
    struct GateWay{
        std::string name;
        std::string gateway;
    };
    std::vector<GateWay> m_gateways;
    ~MachineAddr(){
        freeifaddrs(ifList);
    }
    bool init_addr(){
        if(ifList){
            return true;
        }
        bool bRe = (getifaddrs(&ifList) < 0) ? false : true;
        init();
        return bRe;
    }
    std::vector<Addr> addrs;
    std::string dump() {
        std::stringstream ss;
        for (size_t i = 0; i < addrs.size(); i++) {
            auto& addr = addrs[i];
            ss << "[" << i << "]:";
            ss << "{ ";
            ss << "name:" <<  addr.name << ", ";
            ss << "ip:" <<  addr.ip << ", ";
            ss << "broadcast:" <<  addr.broadcast << ", ";
            ss << "netmask:" <<  addr.netmask << " ";
            ss << "}\n";
        }
        for (size_t i = 0; i < m_gateways.size(); i++) {
            auto& g = m_gateways[i];
            ss << "[" << i << "]:";
            ss << "{ ";
            ss << "name:" <<  g.name << ", ";
            ss << "gateway:" <<  g.gateway << " ";
            ss << "}\n";
        }
        return ss.str();
    }
    std::string get_lan_ip(){
        for (auto& addr : addrs) {
            if(addr.ip.find("192.") != addr.ip.npos){
                return addr.ip;
            }
        }
        return "";
    }
    std::string get_lan_gateway(){
        for (auto& addr : addrs) {
            if(addr.ip.find("192.") != addr.ip.npos){
                for(auto& g : m_gateways){
                    if(g.name == addr.name){
                        return g.gateway;
                    }
                }
            }
        }
        return "";
    }
private:
    struct ifaddrs *ifList = nullptr;

    bool get_gateway(){
        FILE *fp;
        char buf[512];
        char gateway[30];
        char *tmp;
        auto func_process_gate_way_str = [&](){
            sscanf(buf, "%*s%*s%s", gateway);
            char dev_name[64]={0};
            sscanf(buf, "%*s%*s%*s%*s%s", dev_name);
            GateWay g;
            g.name = dev_name;
            g.gateway = gateway;
            m_gateways.push_back(g);
            // printf("default gateway:[%s][%s]\n", dev_name, gateway);
        };

        std::string cmd = "ip route";
        fp = popen(cmd.c_str(), "r");
        if(NULL == fp){
            perror("popen error");
            return "";
        }
        while(fgets(buf, sizeof(buf), fp) != NULL){
            tmp =buf;
            while(*tmp && isspace(*tmp))
                ++ tmp;
            // printf("%s\n", tmp);
            if(strncmp(tmp, "default", strlen("default")) == 0)
                func_process_gate_way_str();
        }

        pclose(fp);
        return true;
    }

    bool init() {
        struct ifaddrs *ifa = NULL;
        struct sockaddr_in *sin = NULL;
        for (ifa = ifList; ifa != NULL; ifa = ifa->ifa_next){
            if(ifa->ifa_addr->sa_family == AF_INET){
                Addr addr;
                addr.name = ifa->ifa_name;
                sin = (struct sockaddr_in *)ifa->ifa_addr;
                addr.ip = inet_ntoa(sin->sin_addr);
                sin = (struct sockaddr_in *)ifa->ifa_dstaddr;
                addr.broadcast = inet_ntoa(sin->sin_addr);
                sin = (struct sockaddr_in *)ifa->ifa_netmask;
                addr.netmask = inet_ntoa(sin->sin_addr);
                addrs.push_back(addr);
            }
        }
        bool bRe = get_gateway();
        return bRe;
    }
};

extern std::shared_ptr<MachineAddr> g_machine_addr;

#endif

#ifdef WIN32

struct MachineAddr {
    struct Addr {
    public:
        std::string ip;
        std::string name;
        std::string broadcast;
        std::string netmask;
    };
    struct GateWay{
        std::string name;
        std::string gateway;
    };
    std::vector<GateWay> m_gateways;
    ~MachineAddr(){
    }
    bool init_addr(){
        return true;
    }
    std::vector<Addr> addrs;
    std::string dump() {
        std::stringstream ss;
        for (size_t i = 0; i < addrs.size(); i++) {
            auto& addr = addrs[i];
            ss << "[" << i << "]:";
            ss << "{ ";
            ss << "name:" <<  addr.name << ", ";
            ss << "ip:" <<  addr.ip << ", ";
            ss << "broadcast:" <<  addr.broadcast << ", ";
            ss << "netmask:" <<  addr.netmask << " ";
            ss << "}\n";
        }
        for (size_t i = 0; i < m_gateways.size(); i++) {
            auto& g = m_gateways[i];
            ss << "[" << i << "]:";
            ss << "{ ";
            ss << "name:" <<  g.name << ", ";
            ss << "gateway:" <<  g.gateway << " ";
            ss << "}\n";
        }
        return ss.str();
    }
    std::string get_lan_ip();
    std::string get_lan_gateway();
private:

    bool get_gateway(){
        return true;
    }
    bool init() {
        bool bRe = get_gateway();
        return bRe;
    }
};

extern std::shared_ptr<MachineAddr> g_machine_addr;

#endif



#endif
