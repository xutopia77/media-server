#include <gtest/gtest.h>
#include "http/HttpCommon.hpp"
#include "http/Request.hpp"
#include "http/Response.hpp"
#include "http/RadixTree.hpp"
#include "http/HttpClient.hpp"
#include "http/HttpServer.hpp"
#include "EventLoop.hpp"
#include "SocketAddr.hpp"
#include "test_port.h"
#include <thread>
#include <chrono>
#include <atomic>
#include <condition_variable>
#include <unistd.h>

using namespace uv::http;

namespace {
// Kernel-sampled free port window; see test_port.h. Fixed ports kept
// colliding with transient holders in the dev environment.
const int kPortBase = test_util::FreePortBase();
}

TEST(HttpCommonTest, HttpVersionToStr) {
    EXPECT_EQ(HttpVersionToStr(HttpVersion::Http1_0), "HTTP/1.0");
    EXPECT_EQ(HttpVersionToStr(HttpVersion::Http1_1), "HTTP/1.1");
    EXPECT_EQ(HttpVersionToStr(HttpVersion::Unknown), "");
}

TEST(HttpCommonTest, GetHttpVersion) {
    std::string str1 = "HTTP/1.0";
    EXPECT_EQ(GetHttpVersion(str1), HttpVersion::Http1_0);
    
    std::string str2 = "HTTP/1.1";
    EXPECT_EQ(GetHttpVersion(str2), HttpVersion::Http1_1);
    
    std::string str3 = "HTTP/2.0";
    EXPECT_EQ(GetHttpVersion(str3), HttpVersion::Unknown);
}

TEST(HttpCommonTest, SplitHttpOfCRLF) {
    std::string str = "line1\r\nline2\r\nline3\r\n\r\nbody content";
    std::vector<std::string> result;
    int count = SplitHttpOfCRLF(str, result);
    
    EXPECT_EQ(count, 19);
    EXPECT_EQ(result.size(), 3);
    EXPECT_EQ(result[0], "line1");
    EXPECT_EQ(result[1], "line2");
    EXPECT_EQ(result[2], "line3");
}

TEST(HttpCommonTest, SplitStrOfSpace) {
    std::string str = "GET /path HTTP/1.1";
    std::vector<std::string> result;
    int count = SplitStrOfSpace(str, result);
    
    EXPECT_EQ(count, 0);
    EXPECT_EQ(result.size(), 3);
    EXPECT_EQ(result[0], "GET");
    EXPECT_EQ(result[1], "/path");
    EXPECT_EQ(result[2], "HTTP/1.1");
}

TEST(HttpCommonTest, GetCommomStringLength) {
    std::string str1 = "hello";
    std::string str2 = "help";
    EXPECT_EQ(GetCommomStringLength(str1, str2), 3);
    
    std::string str3 = "test";
    std::string str4 = "different";
    EXPECT_EQ(GetCommomStringLength(str3, str4), 0);
}

TEST(HttpCommonTest, AppendHead) {
    std::string str1 = "Content-Type: application/json";
    std::map<std::string, std::string> heads;
    
    int result = AppendHead(str1, heads);
    EXPECT_EQ(result, 0);
    EXPECT_EQ(heads["Content-Type"], "application/json");
    
    std::string str2 = "Content-Length: 100";
    result = AppendHead(str2, heads);
    EXPECT_EQ(result, 0);
    EXPECT_EQ(heads["Content-Length"], "100");
}

TEST(RequestTest, DefaultConstructor) {
    Request req;
    EXPECT_EQ(req.getVersion(), HttpVersion::Http1_1);
    EXPECT_EQ(req.getMethod(), Method::Get);
}

TEST(RequestTest, SetVersion) {
    Request req;
    req.setVersion(HttpVersion::Http1_0);
    EXPECT_EQ(req.getVersion(), HttpVersion::Http1_0);
}

TEST(RequestTest, SetMethod) {
    Request req;
    req.setMethod(Method::Post);
    EXPECT_EQ(req.getMethod(), Method::Post);
}

TEST(RequestTest, MethodToStr) {
    EXPECT_EQ(Request::MethodToStr(Method::Get), "GET");
    EXPECT_EQ(Request::MethodToStr(Method::Post), "POST");
    EXPECT_EQ(Request::MethodToStr(Method::Put), "PUT");
    EXPECT_EQ(Request::MethodToStr(Method::Delete), "DELETE");
}

TEST(RequestTest, StrToMethod) {
    std::string str1 = "GET";
    EXPECT_EQ(Request::StrToMethod(str1), Method::Get);
    
    std::string str2 = "POST";
    EXPECT_EQ(Request::StrToMethod(str2), Method::Post);
    
    std::string str3 = "INVALID";
    EXPECT_EQ(Request::StrToMethod(str3), Method::Invalid);
}

TEST(RequestTest, SetPath) {
    Request req;
    std::string path = "/api/users";
    req.setPath(path);
    EXPECT_EQ(req.getPath(), "/api/users");
}

TEST(RequestTest, AppendAndGetHead) {
    Request req;
    std::string key = "Content-Type";
    std::string value = "application/json";
    req.appendHead(key, value);
    
    std::string retrieved = req.getHead(key);
    EXPECT_EQ(retrieved, "application/json");
}

TEST(RequestTest, AppendAndGetUrlParam) {
    Request req;
    std::string key = "id";
    std::string value = "123";
    req.appendUrlParam(key, value);
    
    std::string retrieved = req.getUrlParam(key);
    EXPECT_EQ(retrieved, "123");
}

TEST(RequestTest, SwapContent) {
    Request req;
    std::string content = "Hello, World!";
    req.swapContent(content);
    
    EXPECT_EQ(req.getContent(), "Hello, World!");
    EXPECT_TRUE(content.empty());
}

TEST(RequestTest, Pack) {
    Request req;
    req.setMethod(Method::Get);
    req.setPath("/test");
    
    std::string data;
    int result = req.pack(data);
    
    EXPECT_EQ(result, 0);
    EXPECT_FALSE(data.empty());
    EXPECT_NE(data.find("GET"), std::string::npos);
    EXPECT_NE(data.find("/test"), std::string::npos);
}

TEST(ResponseTest, DefaultConstructor) {
    Response res;
    EXPECT_EQ(res.getVersion(), HttpVersion::Http1_1);
    EXPECT_EQ(res.getStatusCode(), Response::Code::_200);
}

TEST(ResponseTest, ConstructorWithParams) {
    Response res(HttpVersion::Http1_0, Response::Code::_404);
    EXPECT_EQ(res.getVersion(), HttpVersion::Http1_0);
    EXPECT_EQ(res.getStatusCode(), Response::Code::_404);
}

TEST(ResponseTest, SetVersion) {
    Response res;
    res.setVersion(HttpVersion::Http1_0);
    EXPECT_EQ(res.getVersion(), HttpVersion::Http1_0);
}

TEST(ResponseTest, SetStatus) {
    Response res;
    res.setStatus(Response::Code::_404, "Not Found");
    EXPECT_EQ(res.getStatusCode(), Response::Code::_404);
    EXPECT_EQ(res.getStatusInfo(), "Not Found");
}

TEST(ResponseTest, AppendAndGetHead) {
    Response res;
    std::string key = "Content-Type";
    std::string value = "text/html";
    res.appendHead(key, value);
    
    std::string retrieved = res.getHead(key);
    EXPECT_EQ(retrieved, "text/html");
}

TEST(ResponseTest, SwapContent) {
    Response res;
    std::string content = "<html><body>Hello</body></html>";
    res.swapContent(content);
    
    EXPECT_EQ(res.getContent(), "<html><body>Hello</body></html>");
    EXPECT_TRUE(content.empty());
}

TEST(ResponseTest, SwapContentWithContinue) {
    Response res;
    std::string content = "Chunk 1";
    res.swapContent(content, true);
    
    EXPECT_EQ(res.getContent(), "Chunk 1");
    EXPECT_TRUE(res.m_bContinue);
}

TEST(ResponseTest, Pack) {
    Response res;
    res.setStatus(Response::Code::_200, "OK");
    std::string body = "Hello, World!";
    res.swapContent(body);
    
    std::string data;
    int result = res.pack(data);
    
    EXPECT_EQ(result, 0);
    EXPECT_FALSE(data.empty());
    EXPECT_NE(data.find("200"), std::string::npos);
    EXPECT_NE(data.find("OK"), std::string::npos);
    EXPECT_NE(data.find("Hello, World!"), std::string::npos);
}

TEST(RadixTreeTest, SetAndGet) {
    RadixTree<int> tree;
    
    std::string key1 = "hello";
    tree.set(key1, 100);
    
    int value;
    bool found = tree.get(key1, value);
    
    EXPECT_TRUE(found);
    EXPECT_EQ(value, 100);
}

TEST(RadixTreeTest, SetMultipleKeys) {
    RadixTree<int> tree;
    
    tree.set("hello", 100);
    tree.set("world", 200);
    tree.set("help", 300);
    
    int value;
    EXPECT_TRUE(tree.get("hello", value));
    EXPECT_EQ(value, 100);
    
    EXPECT_TRUE(tree.get("world", value));
    EXPECT_EQ(value, 200);
    
    EXPECT_TRUE(tree.get("help", value));
    EXPECT_EQ(value, 300);
}

TEST(RadixTreeTest, GetNonExistentKey) {
    RadixTree<int> tree;
    
    tree.set("hello", 100);
    
    int value;
    bool found = tree.get("nonexistent", value);
    
    EXPECT_FALSE(found);
}

TEST(RadixTreeTest, WildCardMatch) {
    RadixTree<int> tree;
    
    std::string key = "api/*";
    tree.set(key, 999);
    
    int value;
    bool found = tree.get("api/users", value);
    
    EXPECT_TRUE(found);
    EXPECT_EQ(value, 999);
}

TEST(RadixTreeTest, Root) {
    RadixTree<int> tree;
    
    std::string key = "test";
    tree.set(key, 42);
    
    auto root = tree.Root();
    EXPECT_NE(root, nullptr);
}

TEST(RadixTreeTest, OverwriteValue) {
    RadixTree<int> tree;
    
    tree.set("hello", 100);
    tree.set("hello", 200);
    
    int value;
    EXPECT_TRUE(tree.get("hello", value));
    EXPECT_EQ(value, 200);
}

TEST(RadixTreeTest, LongKey) {
    RadixTree<std::string> tree;
    
    std::string key = "this/is/a/very/long/path/to/resource";
    std::string value = "resource_value";
    tree.set(key, value);
    
    std::string retrieved;
    bool found = tree.get(key, retrieved);
    
    EXPECT_TRUE(found);
    EXPECT_EQ(retrieved, "resource_value");
}

TEST(HttpIntegrationTest, RequestResponseCycle) {
    Request req;
    req.setMethod(Method::Get);
    req.setPath("/api/test");
    req.appendHead("Accept", "application/json");
    
    std::string requestData;
    req.pack(requestData);
    
    Response res;
    res.setStatus(Response::Code::_200, "OK");
    res.appendHead("Content-Type", "application/json");
    std::string body = "{\"status\":\"success\"}";
    res.swapContent(body);
    
    std::string responseData;
    res.pack(responseData);
    
    EXPECT_FALSE(requestData.empty());
    EXPECT_FALSE(responseData.empty());
    EXPECT_NE(requestData.find("GET"), std::string::npos);
    EXPECT_NE(responseData.find("200"), std::string::npos);
}

class HttpServerClientTest : public ::testing::Test {
protected:
    void SetUp() override {
        srvLoop_ = nullptr;
        cliLoop_ = nullptr;
        serverStarted_ = false;
        requestSuccess_ = false;
        responseContent_.clear();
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
    std::atomic<bool> requestSuccess_;
    std::string responseContent_;
    std::mutex mtx_;
    std::condition_variable cv_;
};

TEST_F(HttpServerClientTest, BasicGetRequest) {
    const int testPort = kPortBase + 0;
    
    auto srvFunc = [this, testPort]() {
        srvLoop_ = new uv::EventLoop();
        
        uv::SocketAddr addr("0.0.0.0", testPort);
        uv::http::HttpServer server(srvLoop_, addr);
        
        server.Get("/test", [](uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
            resp->setVersion(uv::http::HttpVersion::Http1_1);
            resp->setStatus(uv::http::Response::Code::_200, "OK");
            resp->appendHead("Server", "test-server");
            std::string body = "Hello from server";
            resp->swapContent(body);
        });
        
        server.listen();
        serverStarted_ = true;
        cv_.notify_one();
        
        srvLoop_->run();
    };
    
    auto cliFunc = [this, testPort]() {
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait_for(lock, std::chrono::seconds(2), [this] { return serverStarted_.load(); });
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        cliLoop_ = new uv::EventLoop();
        
        uv::http::HttpRequest client(cliLoop_);
        
        client.setOnResp([this](uv::http::HttpRequest::ReqResult result, uv::http::Response* resp) {
            if (result == uv::http::HttpRequest::ReqResult::Success) {
                std::lock_guard<std::mutex> lock(mtx_);
                requestSuccess_ = true;
                responseContent_ = resp->getContent();
            }
            cv_.notify_one();
        });
        
        auto req = std::make_shared<uv::http::Request>();
        req->setMethod(uv::http::Method::Get);
        req->setUrl("http://127.0.0.1:" + std::to_string(testPort) + "/test");
        
        client.Req(req);
        
        cliLoop_->run();
    };
    
    std::thread srvThread(srvFunc);
    std::thread cliThread(cliFunc);
    
    {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait_for(lock, std::chrono::seconds(5), [this] { return requestSuccess_.load(); });
    }
    
    srvLoop_->stop();
    if (cliLoop_) cliLoop_->stop();
    
    srvThread.join();
    cliThread.join();
    
    EXPECT_TRUE(requestSuccess_);
    EXPECT_EQ(responseContent_, "Hello from server");
}

TEST_F(HttpServerClientTest, PostRequest) {
    const int testPort = kPortBase + 1;
    
    auto srvFunc = [this, testPort]() {
        srvLoop_ = new uv::EventLoop();
        
        uv::SocketAddr addr("0.0.0.0", testPort);
        uv::http::HttpServer server(srvLoop_, addr);
        
        server.Post("/data", [](uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
            resp->setVersion(uv::http::HttpVersion::Http1_1);
            resp->setStatus(uv::http::Response::Code::_200, "OK");
            std::string body = "Received: ";
            body += req.getContent();
            resp->swapContent(body);
        });
        
        server.listen();
        serverStarted_ = true;
        cv_.notify_one();
        
        srvLoop_->run();
    };
    
    auto cliFunc = [this, testPort]() {
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait_for(lock, std::chrono::seconds(2), [this] { return serverStarted_.load(); });
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        cliLoop_ = new uv::EventLoop();
        
        uv::http::HttpRequest client(cliLoop_);
        
        client.setOnResp([this](uv::http::HttpRequest::ReqResult result, uv::http::Response* resp) {
            if (result == uv::http::HttpRequest::ReqResult::Success) {
                std::lock_guard<std::mutex> lock(mtx_);
                requestSuccess_ = true;
                responseContent_ = resp->getContent();
            }
            cv_.notify_one();
        });
        
        auto req = std::make_shared<uv::http::Request>();
        req->setMethod(uv::http::Method::Post);
        req->setUrl("http://127.0.0.1:" + std::to_string(testPort) + "/data");
        std::string content = "test data";
        req->swapContent(content);
        
        client.Req(req);
        
        cliLoop_->run();
    };
    
    std::thread srvThread(srvFunc);
    std::thread cliThread(cliFunc);
    
    {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait_for(lock, std::chrono::seconds(5), [this] { return requestSuccess_.load(); });
    }
    
    srvLoop_->stop();
    if (cliLoop_) cliLoop_->stop();
    
    srvThread.join();
    cliThread.join();
    
    EXPECT_TRUE(requestSuccess_);
    EXPECT_EQ(responseContent_, "Received: test data");
}

TEST_F(HttpServerClientTest, UrlParamParsing) {
    const int testPort = kPortBase + 2;
    
    auto srvFunc = [this, testPort]() {
        srvLoop_ = new uv::EventLoop();
        
        uv::SocketAddr addr("0.0.0.0", testPort);
        uv::http::HttpServer server(srvLoop_, addr);
        
        server.Get("/sum", [](uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
            std::string p1 = req.getUrlParam("a");
            std::string p2 = req.getUrlParam("b");
            
            int sum = 0;
            try {
                sum = std::stoi(p1) + std::stoi(p2);
            } catch (...) {}
            
            resp->setVersion(uv::http::HttpVersion::Http1_1);
            resp->setStatus(uv::http::Response::Code::_200, "OK");
            resp->swapContent(std::to_string(sum));
        });
        
        server.listen();
        serverStarted_ = true;
        cv_.notify_one();
        
        srvLoop_->run();
    };
    
    auto cliFunc = [this, testPort]() {
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait_for(lock, std::chrono::seconds(2), [this] { return serverStarted_.load(); });
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        cliLoop_ = new uv::EventLoop();
        
        uv::http::HttpRequest client(cliLoop_);
        
        client.setOnResp([this](uv::http::HttpRequest::ReqResult result, uv::http::Response* resp) {
            if (result == uv::http::HttpRequest::ReqResult::Success) {
                std::lock_guard<std::mutex> lock(mtx_);
                requestSuccess_ = true;
                responseContent_ = resp->getContent();
            }
            cv_.notify_one();
        });
        
        auto req = std::make_shared<uv::http::Request>();
        req->setMethod(uv::http::Method::Get);
        req->setUrl("http://127.0.0.1:" + std::to_string(testPort) + "/sum?a=10&b=20");
        
        client.Req(req);
        
        cliLoop_->run();
    };
    
    std::thread srvThread(srvFunc);
    std::thread cliThread(cliFunc);
    
    {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait_for(lock, std::chrono::seconds(5), [this] { return requestSuccess_.load(); });
    }
    
    srvLoop_->stop();
    if (cliLoop_) cliLoop_->stop();
    
    srvThread.join();
    cliThread.join();
    
    EXPECT_TRUE(requestSuccess_);
    EXPECT_EQ(responseContent_, "30");
}

TEST_F(HttpServerClientTest, WildcardRoute) {
    const int testPort = kPortBase + 3;
    
    auto srvFunc = [this, testPort]() {
        srvLoop_ = new uv::EventLoop();
        
        uv::SocketAddr addr("0.0.0.0", testPort);
        uv::http::HttpServer server(srvLoop_, addr);
        
        server.Get("/api/*", [](uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
            resp->setVersion(uv::http::HttpVersion::Http1_1);
            resp->setStatus(uv::http::Response::Code::_200, "OK");
            std::string body = "API endpoint: ";
            body += req.getPath();
            resp->swapContent(body);
        });
        
        server.listen();
        serverStarted_ = true;
        cv_.notify_one();
        
        srvLoop_->run();
    };
    
    auto cliFunc = [this, testPort]() {
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait_for(lock, std::chrono::seconds(2), [this] { return serverStarted_.load(); });
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        cliLoop_ = new uv::EventLoop();
        
        uv::http::HttpRequest client(cliLoop_);
        
        client.setOnResp([this](uv::http::HttpRequest::ReqResult result, uv::http::Response* resp) {
            if (result == uv::http::HttpRequest::ReqResult::Success) {
                std::lock_guard<std::mutex> lock(mtx_);
                requestSuccess_ = true;
                responseContent_ = resp->getContent();
            }
            cv_.notify_one();
        });
        
        auto req = std::make_shared<uv::http::Request>();
        req->setMethod(uv::http::Method::Get);
        req->setUrl("http://127.0.0.1:" + std::to_string(testPort) + "/api/users/123");
        
        client.Req(req);
        
        cliLoop_->run();
    };
    
    std::thread srvThread(srvFunc);
    std::thread cliThread(cliFunc);
    
    {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait_for(lock, std::chrono::seconds(5), [this] { return requestSuccess_.load(); });
    }
    
    srvLoop_->stop();
    if (cliLoop_) cliLoop_->stop();
    
    srvThread.join();
    cliThread.join();
    
    EXPECT_TRUE(requestSuccess_);
    EXPECT_EQ(responseContent_, "API endpoint: /api/users/123");
}

