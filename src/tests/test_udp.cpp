// Unit tests for uvpp Udp: echo, bind/read split, local endpoint query,
// close exactly-once semantics.
#include <gtest/gtest.h>
#include "EventLoop.hpp"
#include "Udp.hpp"
#include "SocketAddr.hpp"
#include "Timer.hpp"
#include "test_port.h"
#include <string>

namespace {
const int kUdpPortBase = test_util::FreePortBase();
}

// Server and client Udp objects on one loop: client sends, server echoes,
// client receives and stops the loop. Also verifies get_sock_name() on an
// ephemeral port and that send() works from inside loop callbacks.
TEST(UdpEchoTest, BasicEcho) {
    const uint16_t testPort = (uint16_t)(kUdpPortBase + 0);
    uv::EventLoop loop;

    uv::SocketAddr srv_addr("0.0.0.0", testPort, uv::SocketAddr::Ipv4);
    uv::SocketAddr cli_bind("127.0.0.1", 0, uv::SocketAddr::Ipv4);

    uv::Udp srv(&loop);
    ASSERT_EQ(srv.bindAndRead(srv_addr), 0);

    // bound endpoint must report the requested port
    uv::SocketAddr srv_local;
    srv.get_sock_name(srv_local);
    EXPECT_EQ(srv_local.getPort(), testPort);

    srv.set_msg_cbk([&srv](uv::SocketAddr& from, const char* buf, size_t len) {
        std::string msg(buf, len);
        std::string echo = "echo: " + msg;
        srv.send(from, echo.c_str(), (unsigned)echo.size());
    });

    uv::Udp cli(&loop);
    ASSERT_EQ(cli.bindAndRead(cli_bind), 0);

    // ephemeral port must be observable
    uv::SocketAddr cli_local;
    cli.get_sock_name(cli_local);
    EXPECT_NE(cli_local.getPort(), 0);

    std::string received;
    cli.set_msg_cbk([&](uv::SocketAddr&, const char* buf, size_t len) {
        received = std::string(buf, len);
        loop.stop();
    });

    uv::SocketAddr dst("127.0.0.1", testPort, uv::SocketAddr::Ipv4);
    uv::Timer kick(&loop, 50, 0, [&](uv::Timer*) {
        cli.send(dst, "hello udp", 9);
    });
    kick.start();

    uv::Timer guard(&loop, 3000, 0, [&](uv::Timer*) {
        loop.stop();
    });
    guard.start();

    loop.run();
    EXPECT_EQ(received, "echo: hello udp");
}

// bind() without start_read() must not crash nor receive; arming read later
// delivers the datagram sent afterwards.
TEST(UdpEchoTest, BindWithoutReadThenStart) {
    const uint16_t testPort = (uint16_t)(kUdpPortBase + 1);
    uv::EventLoop loop;

    uv::SocketAddr srv_addr("0.0.0.0", testPort, uv::SocketAddr::Ipv4);
    uv::SocketAddr cli_bind("127.0.0.1", 0, uv::SocketAddr::Ipv4);

    uv::Udp srv(&loop);
    ASSERT_EQ(srv.bind(srv_addr), 0);

    std::string received;
    srv.set_msg_cbk([&](uv::SocketAddr&, const char* buf, size_t len) {
        received = std::string(buf, len);
        loop.stop();
    });

    uv::Udp cli(&loop);
    ASSERT_EQ(cli.bindAndRead(cli_bind), 0);

    // arm the read loop 100ms after the loop starts, then receive
    uv::Timer arm(&loop, 100, 0, [&](uv::Timer*) {
        ASSERT_EQ(srv.start_read(), 0);
    });
    arm.start();

    uv::SocketAddr dst("127.0.0.1", testPort, uv::SocketAddr::Ipv4);
    uv::Timer kick(&loop, 200, 0, [&](uv::Timer*) {
        cli.send(dst, "late read", 9);
    });
    kick.start();

    uv::Timer guard(&loop, 3000, 0, [&](uv::Timer*) {
        loop.stop();
    });
    guard.start();

    loop.run();
    EXPECT_EQ(received, "late read");
}

// close(cb) fires the callback exactly once; a second close() must neither
// crash nor re-fire, and the destructor must be safe afterwards.
TEST(UdpEchoTest, CloseExactlyOnce) {
    const uint16_t testPort = (uint16_t)(kUdpPortBase + 2);
    uv::EventLoop loop;

    uv::SocketAddr bind_addr("0.0.0.0", testPort, uv::SocketAddr::Ipv4);

    uv::Udp udp(&loop);
    ASSERT_EQ(udp.bindAndRead(bind_addr), 0);

    int closeCount = 0;
    uv::Timer kick(&loop, 50, 0, [&](uv::Timer*) {
        udp.close([&]() { closeCount++; });
        udp.close([&]() { closeCount++; });  // no-op, must not re-fire
        loop.stop();
    });
    kick.start();

    uv::Timer guard(&loop, 3000, 0, [&](uv::Timer*) {
        loop.stop();
    });
    guard.start();

    loop.run();
    EXPECT_EQ(closeCount, 1);
}
