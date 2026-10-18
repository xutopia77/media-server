
#include "utils.h"
#include <memory>
#include "appKernel.h"

#ifdef WIN32
std::string MachineAddr::get_lan_ip(){
    return "192.168.1.4";
}
std::string MachineAddr::get_lan_gateway(){
    return "192.168.1.1";
}

#endif

std::shared_ptr<MachineAddr> g_machine_addr;
