#include <gtest/gtest.h>
#include "utils.h"

TEST(UtilsTest, MachineAddrInit) {
    std::shared_ptr<MachineAddr> machine_addr = std::make_shared<MachineAddr>();
    ASSERT_NE(machine_addr, nullptr);
    EXPECT_TRUE(machine_addr->init_addr());
}

TEST(UtilsTest, MachineAddrGetLanIp) {
    std::shared_ptr<MachineAddr> machine_addr = std::make_shared<MachineAddr>();
    machine_addr->init_addr();
    
    std::string ip = machine_addr->get_lan_ip();
    EXPECT_FALSE(ip.empty());
    EXPECT_NE(ip.find("."), std::string::npos);
}

TEST(UtilsTest, MachineAddrGetLanGateway) {
    std::shared_ptr<MachineAddr> machine_addr = std::make_shared<MachineAddr>();
    machine_addr->init_addr();
    
    std::string gateway = machine_addr->get_lan_gateway();
    EXPECT_FALSE(gateway.empty());
    EXPECT_NE(gateway.find("."), std::string::npos);
}

TEST(UtilsTest, MachineAddrDump) {
    std::shared_ptr<MachineAddr> machine_addr = std::make_shared<MachineAddr>();
    machine_addr->init_addr();
    
    std::string dump = machine_addr->dump();
    EXPECT_FALSE(dump.empty());
}

TEST(UtilsTest, MachineAddrAddrsNotEmpty) {
    std::shared_ptr<MachineAddr> machine_addr = std::make_shared<MachineAddr>();
    machine_addr->init_addr();
    
    EXPECT_GT(machine_addr->addrs.size(), 0);
}

TEST(UtilsTest, MachineAddrGatewaysNotEmpty) {
    std::shared_ptr<MachineAddr> machine_addr = std::make_shared<MachineAddr>();
    machine_addr->init_addr();
    
    EXPECT_GT(machine_addr->m_gateways.size(), 0);
}
