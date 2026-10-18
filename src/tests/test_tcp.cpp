#include <gtest/gtest.h>
#include "EventLoop.hpp"
#include "net/tcp/TcpCli.hpp"
#include "net/tcp/TcpSrv.hpp"
#include "Timer.hpp"
#include "SocketAddr.hpp"
#include "test_port.h"
#include <thread>
#include <chrono>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <memory>
#include <string>
#include <unistd.h>

namespace {
// Kernel-sampled free port window; see test_port.h. Fixed ports kept
// colliding with transient holders in the dev environment.
const int kPortBase = test_util::FreePortBase();
}

class TcpEchoTest : public ::testing::Test {
protected:
    void SetUp() override {
        srvLoop_ = nullptr;
        cliLoop_ = nullptr;
        serverStarted_ = false;
        clientConnected_ = false;
        messageReceived_ = false;
        testComplete_ = false;
        receivedMessage_.clear();
    }

    void TearDown() override {
        if (srvLoop_) {
            delete srvLoop_;
            srvLoop_ = nullptr;
        }
        if (cliLoop_) {
            delete cliLoop_;
            cliLoop_ = nullptr;
        }
    }

    uv::EventLoop* srvLoop_;
    uv::EventLoop* cliLoop_;
    std::atomic<bool> serverStarted_;
    std::atomic<bool> clientConnected_;
    std::atomic<bool> messageReceived_;
    std::atomic<bool> testComplete_;
    std::string receivedMessage_;
    std::mutex mtx_;
    std::condition_variable cv_;
};

TEST_F(TcpEchoTest, BasicEcho) {
    const uint16_t testPort = kPortBase + 0;
    const std::string testMessage = "hello tcp";
    const std::string expectedEcho = "echo: hello tcp";

    auto srvFunc = [this, testPort]() {
        srvLoop_ = new uv::EventLoop();
        
        auto tcpSrv = uv::TcpSrv::New(srvLoop_);
        
        tcpSrv->set_msg_cbk([this](uv::TcpConnectionPtr conn, const char* buf, ssize_t len) {
            if (buf && len > 0) {
                std::string msg(buf, len);
                std::string echo = "echo: " + msg;
                conn->write(echo.c_str(), echo.size(), nullptr);
            }
        });
        
        uv::SocketAddr addr("0.0.0.0", testPort, uv::SocketAddr::Ipv4);
        tcpSrv->bindAndListen(addr);
        
        serverStarted_ = true;
        cv_.notify_one();
        
        srvLoop_->run();
    };
    
    auto cliFunc = [this, testPort, testMessage]() {
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait_for(lock, std::chrono::milliseconds(500), [this] { return serverStarted_.load(); });
        }
        
        cliLoop_ = new uv::EventLoop();
        
        auto tcpCli = std::make_shared<uv::TcpCli>(cliLoop_);
        
        tcpCli->set_status_cbk([this, tcpCli, testMessage](uv::TcpConStatus status) {
            if (status == uv::TcpConStatus::Success) {
                clientConnected_ = true;
                tcpCli->write(testMessage.c_str(), testMessage.size(), nullptr);
            }
        });
        
        tcpCli->set_msg_cbk([this](const char* buf, ssize_t len) {
            if (buf && len > 0) {
                std::lock_guard<std::mutex> lock(mtx_);
                receivedMessage_ = std::string(buf, len);
                messageReceived_ = true;
                cv_.notify_one();
            }
        });
        
        uv::SocketAddr addr("127.0.0.1", testPort, uv::SocketAddr::Ipv4);
        tcpCli->connect(addr);
        
        uv::Timer* pTimer = new uv::Timer(cliLoop_, 2000, 0, [this](uv::Timer* handle) {
            testComplete_ = true;
            if (cliLoop_) cliLoop_->stop();
        });
        pTimer->start();
        
        cliLoop_->run();
        delete pTimer;
    };
    
    std::thread srvThread(srvFunc);
    std::thread cliThread(cliFunc);
    
    {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait_for(lock, std::chrono::milliseconds(2500), [this] { return messageReceived_.load(); });
    }
    
    srvLoop_->stop();
    if (cliLoop_) cliLoop_->stop();
    
    srvThread.join();
    cliThread.join();
    
    EXPECT_TRUE(clientConnected_);
    EXPECT_TRUE(messageReceived_);
    EXPECT_EQ(receivedMessage_, expectedEcho);
}

TEST_F(TcpEchoTest, MultipleMessages) {
    const uint16_t testPort = kPortBase + 1;
    const int messageCount = 3;
    std::atomic<int> receivedCount{0};
    std::vector<std::string> receivedMessages;

    auto srvFunc = [this, testPort]() {
        srvLoop_ = new uv::EventLoop();
        
        auto tcpSrv = uv::TcpSrv::New(srvLoop_);
        
        tcpSrv->set_msg_cbk([](uv::TcpConnectionPtr conn, const char* buf, ssize_t len) {
            if (buf && len > 0) {
                std::string msg(buf, len);
                std::string echo = "echo: " + msg;
                conn->write(echo.c_str(), echo.size(), nullptr);
            }
        });
        
        uv::SocketAddr addr("0.0.0.0", testPort, uv::SocketAddr::Ipv4);
        tcpSrv->bindAndListen(addr);
        
        serverStarted_ = true;
        cv_.notify_one();
        
        srvLoop_->run();
    };
    
    auto cliFunc = [this, testPort, messageCount, &receivedCount, &receivedMessages]() {
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait_for(lock, std::chrono::milliseconds(500), [this] { return serverStarted_.load(); });
        }
        
        cliLoop_ = new uv::EventLoop();
        
        auto tcpCli = std::make_shared<uv::TcpCli>(cliLoop_);
        
        int sendCount = 0;
        tcpCli->set_status_cbk([this, tcpCli, &sendCount](uv::TcpConStatus status) {
            if (status == uv::TcpConStatus::Success) {
                clientConnected_ = true;
                tcpCli->write("msg1", 4, nullptr);
            }
        });
        
        tcpCli->set_msg_cbk([this, tcpCli, &receivedCount, &receivedMessages, &sendCount](const char* buf, ssize_t len) {
            if (buf && len > 0) {
                std::lock_guard<std::mutex> lock(mtx_);
                receivedMessages.push_back(std::string(buf, len));
                receivedCount++;
                if (receivedCount >= 3) {
                    messageReceived_ = true;
                }
                cv_.notify_one();
                
                sendCount++;
                if (sendCount == 1) {
                    tcpCli->write("msg2", 4, nullptr);
                } else if (sendCount == 2) {
                    tcpCli->write("msg3", 4, nullptr);
                }
            }
        });
        
        uv::SocketAddr addr("127.0.0.1", testPort, uv::SocketAddr::Ipv4);
        tcpCli->connect(addr);
        
        uv::Timer* pTimer = new uv::Timer(cliLoop_, 2000, 0, [this](uv::Timer* handle) {
            testComplete_ = true;
            if (cliLoop_) cliLoop_->stop();
        });
        pTimer->start();
        
        cliLoop_->run();
        delete pTimer;
    };
    
    std::thread srvThread(srvFunc);
    std::thread cliThread(cliFunc);
    
    {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait_for(lock, std::chrono::milliseconds(2500), [this] { return messageReceived_.load(); });
    }
    
    srvLoop_->stop();
    if (cliLoop_) cliLoop_->stop();
    
    srvThread.join();
    cliThread.join();
    
    EXPECT_TRUE(clientConnected_);
    EXPECT_EQ(receivedCount.load(), messageCount);
    EXPECT_EQ(receivedMessages.size(), messageCount);
}

TEST_F(TcpEchoTest, ConnectionFailure) {
    const uint16_t testPort = kPortBase + 2;
    
    auto cliFunc = [this, testPort]() {
        cliLoop_ = new uv::EventLoop();
        
        auto tcpCli = std::make_shared<uv::TcpCli>(cliLoop_);
        
        tcpCli->set_status_cbk([this](uv::TcpConStatus status) {
            if (status == uv::TcpConStatus::Error) {
                clientConnected_ = false;
                cv_.notify_one();
            }
        });
        
        uv::SocketAddr addr("127.0.0.1", testPort, uv::SocketAddr::Ipv4);
        tcpCli->connect(addr);
        
        uv::Timer* pTimer = new uv::Timer(cliLoop_, 1500, 0, [this](uv::Timer* handle) {
            if (cliLoop_) cliLoop_->stop();
        });
        pTimer->start();
        
        cliLoop_->run();
        delete pTimer;
    };
    
    std::thread cliThread(cliFunc);
    
    {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait_for(lock, std::chrono::milliseconds(2000));
    }
    
    if (cliLoop_) cliLoop_->stop();
    cliThread.join();
    
    EXPECT_FALSE(clientConnected_);
}

TEST_F(TcpEchoTest, LargeMessage) {
    const uint16_t testPort = kPortBase + 3;
    const size_t largeSize = 10000;
    std::string largeMessage(largeSize, 'A');
    std::atomic<size_t> totalReceived{0};

    auto srvFunc = [this, testPort]() {
        srvLoop_ = new uv::EventLoop();
        
        auto tcpSrv = uv::TcpSrv::New(srvLoop_);
        
        tcpSrv->set_msg_cbk([](uv::TcpConnectionPtr conn, const char* buf, ssize_t len) {
            if (buf && len > 0) {
                conn->write(buf, len, nullptr);
            }
        });
        
        uv::SocketAddr addr("0.0.0.0", testPort, uv::SocketAddr::Ipv4);
        tcpSrv->bindAndListen(addr);
        
        serverStarted_ = true;
        cv_.notify_one();
        
        srvLoop_->run();
    };
    
    auto cliFunc = [this, testPort, largeMessage, largeSize, &totalReceived]() {
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait_for(lock, std::chrono::milliseconds(500), [this] { return serverStarted_.load(); });
        }
        
        cliLoop_ = new uv::EventLoop();
        
        auto tcpCli = std::make_shared<uv::TcpCli>(cliLoop_);
        
        tcpCli->set_status_cbk([this, tcpCli, largeMessage](uv::TcpConStatus status) {
            if (status == uv::TcpConStatus::Success) {
                clientConnected_ = true;
                tcpCli->write(largeMessage.c_str(), largeMessage.size(), nullptr);
            }
        });
        
        tcpCli->set_msg_cbk([this, largeSize, &totalReceived](const char* buf, ssize_t len) {
            if (buf && len > 0) {
                totalReceived += len;
                if (totalReceived >= largeSize) {
                    messageReceived_ = true;
                    cv_.notify_one();
                }
            }
        });
        
        uv::SocketAddr addr("127.0.0.1", testPort, uv::SocketAddr::Ipv4);
        tcpCli->connect(addr);
        
        uv::Timer* pTimer = new uv::Timer(cliLoop_, 3000, 0, [this](uv::Timer* handle) {
            testComplete_ = true;
            if (cliLoop_) cliLoop_->stop();
        });
        pTimer->start();
        
        cliLoop_->run();
        delete pTimer;
    };
    
    std::thread srvThread(srvFunc);
    std::thread cliThread(cliFunc);
    
    {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait_for(lock, std::chrono::milliseconds(3500), [this] { return messageReceived_.load(); });
    }
    
    srvLoop_->stop();
    if (cliLoop_) cliLoop_->stop();

    srvThread.join();
    cliThread.join();

    EXPECT_TRUE(clientConnected_);
    EXPECT_TRUE(messageReceived_);
    EXPECT_GE(totalReceived.load(), largeSize);
}

// Regression: TcpConImpl::close() is guarded by m_b_closed - the first close's
// completion callback must fire exactly once, and a second close() (e.g. from
// the business layer) must be a no-op that neither overwrites nor re-triggers it.
TEST_F(TcpEchoTest, CloseGuardFirstCloseWins) {
    const uint16_t testPort = kPortBase + 4;
    std::atomic<int> cb1Count{0};
    std::atomic<int> cb2Count{0};
    std::atomic<bool> businessCloseSeen{false};

    auto srvFunc = [&]() {
        srvLoop_ = new uv::EventLoop();
        auto tcpSrv = uv::TcpSrv::New(srvLoop_);

        tcpSrv->set_new_con_cbk([&](std::weak_ptr<uv::TcpCon> wp) {
            // double-close on accept, in loop thread: exercises the m_b_closed guard
            auto conn = wp.lock();
            if (!conn) return;
            conn->close([&](std::string&) { cb1Count++; });
            conn->close([&](std::string&) { cb2Count++; });
            clientConnected_ = true;
            cv_.notify_one();
        });
        tcpSrv->set_close_cbk([&](std::weak_ptr<uv::TcpCon>) {
            businessCloseSeen = true;
            cv_.notify_one();
        });

        uv::SocketAddr addr("0.0.0.0", testPort, uv::SocketAddr::Ipv4);
        tcpSrv->bindAndListen(addr);
        serverStarted_ = true;
        cv_.notify_one();
        srvLoop_->run();
    };

    auto cliFunc = [&]() {
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait_for(lock, std::chrono::milliseconds(500), [this] { return serverStarted_.load(); });
        }
        cliLoop_ = new uv::EventLoop();
        auto tcpCli = std::make_shared<uv::TcpCli>(cliLoop_);
        uv::SocketAddr addr("127.0.0.1", testPort, uv::SocketAddr::Ipv4);
        tcpCli->connect(addr);

        uv::Timer* pTimer = new uv::Timer(cliLoop_, 2000, 0, [this](uv::Timer*) {
            if (cliLoop_) cliLoop_->stop();
        });
        pTimer->start();
        cliLoop_->run();
        delete pTimer;
    };

    std::thread srvThread(srvFunc);
    std::thread cliThread(cliFunc);

    // wait for the close chain to complete
    {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait_for(lock, std::chrono::milliseconds(2500), [&] { return businessCloseSeen.load(); });
    }

    srvLoop_->stop();
    if (cliLoop_) cliLoop_->stop();
    srvThread.join();
    cliThread.join();

    EXPECT_EQ(cb1Count.load(), 1);   // first close callback fired exactly once
    EXPECT_EQ(cb2Count.load(), 0);   // second close() must be a no-op
    EXPECT_TRUE(businessCloseSeen);  // business close notify (internal cbk) still runs
}

// Regression: closing the whole server with a live connection must notify the
// business close callback for that connection, without clearing the connection
// map while uv_close is pending (premature destruction / UAF).
TEST_F(TcpEchoTest, ServerCloseNotifiesActiveConnections) {
    const uint16_t testPort = kPortBase + 5;
    std::atomic<int> businessCloseCount{0};
    std::atomic<bool> srvCloseDone{false};

    auto srvFunc = [&]() {
        srvLoop_ = new uv::EventLoop();
        auto tcpSrv = uv::TcpSrv::New(srvLoop_);

        tcpSrv->set_msg_cbk([&](uv::TcpConnectionPtr, const char* buf, ssize_t len) {
            if (buf && len > 0 && std::string(buf, len) == "bye") {
                // close the whole server in loop thread while a connection is live
                tcpSrv->close([&]() {
                    srvCloseDone = true;
                    cv_.notify_one();
                });
            }
        });
        tcpSrv->set_close_cbk([&](std::weak_ptr<uv::TcpCon>) {
            businessCloseCount++;
            cv_.notify_one();
        });

        uv::SocketAddr addr("0.0.0.0", testPort, uv::SocketAddr::Ipv4);
        tcpSrv->bindAndListen(addr);
        serverStarted_ = true;
        cv_.notify_one();
        srvLoop_->run();
    };

    auto cliFunc = [&]() {
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait_for(lock, std::chrono::milliseconds(500), [this] { return serverStarted_.load(); });
        }
        cliLoop_ = new uv::EventLoop();
        auto tcpCli = std::make_shared<uv::TcpCli>(cliLoop_);
        tcpCli->set_status_cbk([tcpCli](uv::TcpConStatus status) {
            if (status == uv::TcpConStatus::Success) {
                tcpCli->write("bye", 3, nullptr);
            }
        });
        uv::SocketAddr addr("127.0.0.1", testPort, uv::SocketAddr::Ipv4);
        tcpCli->connect(addr);

        uv::Timer* pTimer = new uv::Timer(cliLoop_, 2000, 0, [this](uv::Timer*) {
            if (cliLoop_) cliLoop_->stop();
        });
        pTimer->start();
        cliLoop_->run();
        delete pTimer;
    };

    std::thread srvThread(srvFunc);
    std::thread cliThread(cliFunc);

    {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait_for(lock, std::chrono::milliseconds(2500), [&] {
            return srvCloseDone.load() && businessCloseCount.load() > 0;
        });
    }

    srvLoop_->stop();
    if (cliLoop_) cliLoop_->stop();
    srvThread.join();
    cliThread.join();

    EXPECT_EQ(businessCloseCount.load(), 1);
    EXPECT_TRUE(srvCloseDone);
}
