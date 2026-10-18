// Unit tests for uvpp SSL TCP: SslTcpCli <-> TcpSrv::New(crt, key) echo over
// a full TLS handshake. Certificates come from the repo's bin/data/cert;
// the test skips when they are not present.
#include <gtest/gtest.h>
#include "EventLoop.hpp"
#include "TcpCli.hpp"
#include "TcpSrv.hpp"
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
#include <sys/stat.h>

#ifndef X_TEST_CERT_DIR
#define X_TEST_CERT_DIR ""
#endif

namespace {
const int kSslPortBase = test_util::FreePortBase();

bool file_exists(const std::string& path) {
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}
}  // namespace

class SslTcpEchoTest : public ::testing::Test {
protected:
    void SetUp() override {
        cert_ = X_TEST_CERT_DIR "/server-cert.pem";
        key_ = X_TEST_CERT_DIR "/server-key.pem";
        if (!file_exists(cert_) || !file_exists(key_)) {
            GTEST_SKIP() << "test certificates not found under " << X_TEST_CERT_DIR;
        }
        srvLoop_ = nullptr;
        cliLoop_ = nullptr;
        serverStarted_ = false;
        clientConnected_ = false;
        messageReceived_ = false;
        receivedMessage_.clear();
    }

    void TearDown() override {
        delete srvLoop_;
        delete cliLoop_;
    }

    std::string cert_;
    std::string key_;
    uv::EventLoop* srvLoop_ = nullptr;
    uv::EventLoop* cliLoop_ = nullptr;
    std::atomic<bool> serverStarted_{false};
    std::atomic<bool> clientConnected_{false};
    std::atomic<bool> messageReceived_{false};
    std::string receivedMessage_;
    std::mutex mtx_;
    std::condition_variable cv_;
};

TEST_F(SslTcpEchoTest, BasicEcho) {
    const uint16_t testPort = (uint16_t)(kSslPortBase + 0);
    const std::string testMessage = "hello tls";

    auto srvFunc = [this, testPort]() {
        srvLoop_ = new uv::EventLoop();

        auto tcpSrv = uv::TcpSrv::New(cert_, key_, srvLoop_);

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

        auto tcpCli = std::make_shared<uv::SslTcpCli>(cliLoop_);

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

        uv::Timer* pTimer = new uv::Timer(cliLoop_, 4000, 0, [this](uv::Timer*) {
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
        cv_.wait_for(lock, std::chrono::milliseconds(5000), [this] { return messageReceived_.load(); });
    }

    srvLoop_->stop();
    if (cliLoop_) cliLoop_->stop();

    srvThread.join();
    cliThread.join();

    EXPECT_TRUE(clientConnected_);
    EXPECT_TRUE(messageReceived_);
    EXPECT_EQ(receivedMessage_, "echo: " + testMessage);
}
