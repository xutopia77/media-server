#include <gtest/gtest.h>
#include "http/HttpCommon.hpp"
#include "http/Request.hpp"
#include "http/Response.hpp"
#include "http/HttpClient.hpp"
#include "EventLoop.hpp"
#include "SocketAddr.hpp"
#include "json.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <poll.h>
#include <errno.h>
#include <unistd.h>
#include <thread>
#include <chrono>
#include <atomic>
#include <condition_variable>
#include <mutex>

using json = nlohmann::json;

class RoomApiTest : public ::testing::Test {
protected:
    // these are integration-style cases hitting a live room-api server,
    // skip (not fail) when running as pure unit tests without the server
    void SetUp() override {
        if (!serverUp()) {
            GTEST_SKIP() << "room api server (127.0.0.1:38080) not running, skip integration case";
        }
    }

    // non-blocking probe: a dead port must be detected quickly, not block the suite
    static bool serverUp() {
        int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
        if (fd < 0) {
            return false;
        }
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(38080);
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        bool up = false;
        int rst = ::connect(fd, (const sockaddr*)&addr, sizeof(addr));
        if (rst == 0) {
            up = true;
        } else if (errno == EINPROGRESS) {
            pollfd p{};
            p.fd = fd;
            p.events = POLLOUT;
            if (::poll(&p, 1, 200) > 0) {
                int err = 0;
                socklen_t elen = sizeof(err);
                ::getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &elen);
                up = (err == 0);
            }
        }
        ::close(fd);
        return up;
    }

    void TearDown() override {
    }

    struct HttpResponse {
        bool success = false;
        int code = -1;
        std::string content;
        std::string error;
    };

    HttpResponse doHttpRequest(const std::string& method, const std::string& path, const json& body) {
        const int testPort = 38080;
        HttpResponse result;
        
        uv::EventLoop loop;
        uv::http::HttpRequest client(&loop);
        
        std::atomic<bool> done{false};
        
        client.setOnResp([&](uv::http::HttpRequest::ReqResult reqResult, uv::http::Response* resp) {
            if (reqResult == uv::http::HttpRequest::ReqResult::Success) {
                result.success = true;
                result.content = resp->getContent();
                try {
                    json respJson = json::parse(result.content);
                    result.code = respJson.value("code", -1);
                } catch (...) {
                    result.error = "JSON parse error";
                }
            } else {
                result.error = "Request failed: " + std::to_string(static_cast<int>(reqResult));
            }
            done = true;
            loop.stop();
        });
        
        auto req = std::make_shared<uv::http::Request>();
        req->setMethod(method == "POST" ? uv::http::Method::Post : uv::http::Method::Get);
        req->setUrl("http://127.0.0.1:" + std::to_string(testPort) + path);
        req->appendHead("Content-Type", "application/json");
        
        std::string bodyStr = body.dump();
        req->swapContent(bodyStr);
        
        client.Req(req);
        
        // joined timeout watchdog: must out-live run() but never touch the loop
        // after this function returns (detached threads caused UAF here)
        std::thread timeoutThread([&loop, &done]() {
            for (int i = 0; i < 100 && !done; i++) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            if (!done) {
                loop.stop();
            }
        });
        
        loop.run();
        timeoutThread.join();
        
        return result;
    }
};

TEST_F(RoomApiTest, JoinRoomSuccess) {
    json body;
    body["roomId"] = "test_room_001";
    body["uid"] = "user_001";
    body["nickname"] = "TestUser";
    
    HttpResponse resp = doHttpRequest("POST", "/api/v1/rtc/room/join", body);
    
    EXPECT_TRUE(resp.success) << "Error: " << resp.error;
    EXPECT_EQ(resp.code, 0) << "Response: " << resp.content;
    
    if (resp.success && resp.code == 0) {
        try {
            json respJson = json::parse(resp.content);
            EXPECT_TRUE(respJson.contains("data"));
        } catch (...) {
            FAIL() << "Failed to parse response JSON";
        }
    }
}

TEST_F(RoomApiTest, JoinRoomWithUserList) {
    json body1;
    body1["roomId"] = "test_room_002";
    body1["uid"] = "user_list_001";
    
    HttpResponse resp1 = doHttpRequest("POST", "/api/v1/rtc/room/join", body1);
    EXPECT_TRUE(resp1.success) << "Error: " << resp1.error;
    EXPECT_EQ(resp1.code, 0) << "Response: " << resp1.content;
    
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    json body2;
    body2["roomId"] = "test_room_002";
    body2["uid"] = "user_list_002";
    
    HttpResponse resp2 = doHttpRequest("POST", "/api/v1/rtc/room/join", body2);
    EXPECT_TRUE(resp2.success) << "Error: " << resp2.error;
    EXPECT_EQ(resp2.code, 0) << "Response: " << resp2.content;
    
    if (resp2.success && resp2.code == 0) {
        try {
            json respJson = json::parse(resp2.content);
            if (respJson.contains("data") && respJson["data"].contains("users")) {
                EXPECT_GE(respJson["data"]["users"].size(), 2);
            }
        } catch (...) {
        }
    }
}

TEST_F(RoomApiTest, DuplicateJoin) {
    json body;
    body["roomId"] = "test_room_003";
    body["uid"] = "duplicate_user";
    
    HttpResponse resp1 = doHttpRequest("POST", "/api/v1/rtc/room/join", body);
    EXPECT_TRUE(resp1.success) << "Error: " << resp1.error;
    EXPECT_EQ(resp1.code, 0) << "Response: " << resp1.content;
    
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    HttpResponse resp2 = doHttpRequest("POST", "/api/v1/rtc/room/join", body);
    EXPECT_TRUE(resp2.success) << "Error: " << resp2.error;
    EXPECT_NE(resp2.code, 0) << "Duplicate join should fail";
}

TEST_F(RoomApiTest, LeaveRoom) {
    json joinBody;
    joinBody["roomId"] = "test_room_004";
    joinBody["uid"] = "leave_user";
    
    HttpResponse joinResp = doHttpRequest("POST", "/api/v1/rtc/room/join", joinBody);
    EXPECT_TRUE(joinResp.success) << "Error: " << joinResp.error;
    EXPECT_EQ(joinResp.code, 0) << "Response: " << joinResp.content;
    
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    json leaveBody;
    leaveBody["roomId"] = "test_room_004";
    leaveBody["uid"] = "leave_user";
    
    HttpResponse leaveResp = doHttpRequest("POST", "/api/v1/rtc/room/leave", leaveBody);
    EXPECT_TRUE(leaveResp.success) << "Error: " << leaveResp.error;
    EXPECT_EQ(leaveResp.code, 0) << "Response: " << leaveResp.content;
}

TEST_F(RoomApiTest, LeaveNonExistentRoom) {
    json body;
    body["roomId"] = "non_existent_room_xxx";
    body["uid"] = "ghost_user";
    
    HttpResponse resp = doHttpRequest("POST", "/api/v1/rtc/room/leave", body);
    EXPECT_TRUE(resp.success) << "Error: " << resp.error;
    EXPECT_NE(resp.code, 0) << "Leave non-existent room should fail";
}

TEST_F(RoomApiTest, KeepAlive) {
    json joinBody;
    joinBody["roomId"] = "test_room_005";
    joinBody["uid"] = "keepalive_user";
    
    HttpResponse joinResp = doHttpRequest("POST", "/api/v1/rtc/room/join", joinBody);
    EXPECT_TRUE(joinResp.success) << "Error: " << joinResp.error;
    EXPECT_EQ(joinResp.code, 0) << "Response: " << joinResp.content;
    
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    json keepAliveBody;
    keepAliveBody["roomId"] = "test_room_005";
    keepAliveBody["uid"] = "keepalive_user";
    
    HttpResponse keepAliveResp = doHttpRequest("POST", "/api/v1/rtc/room/keepalive", keepAliveBody);
    EXPECT_TRUE(keepAliveResp.success) << "Error: " << keepAliveResp.error;
    EXPECT_EQ(keepAliveResp.code, 0) << "Response: " << keepAliveResp.content;
}

TEST_F(RoomApiTest, MultipleUsersJoinSameRoom) {
    const int userCount = 5;
    std::vector<std::thread> threads;
    std::atomic<int> successCount{0};
    std::mutex mtx;
    
    auto joinRoom = [&](const std::string& uid) {
        json body;
        body["roomId"] = "test_room_multi_users";
        body["uid"] = uid;
        
        HttpResponse resp = doHttpRequest("POST", "/api/v1/rtc/room/join", body);
        
        if (resp.success && resp.code == 0) {
            std::lock_guard<std::mutex> lock(mtx);
            successCount++;
        }
    };
    
    for (int i = 0; i < userCount; i++) {
        std::string uid = "multi_user_" + std::to_string(i);
        threads.emplace_back([joinRoom, uid]() { joinRoom(uid); });
    }
    
    for (auto& t : threads) {
        t.join();
    }
    
    EXPECT_EQ(successCount, userCount);
}
