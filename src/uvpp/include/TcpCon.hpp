#ifndef _TCP_CON_HPP
#define _TCP_CON_HPP

#include <memory>

#include <chrono>
#include <functional>
#include <atomic>
#include <string>

#include "EventLoop.hpp"
#include "ListBuffer.hpp"
#include "CycleBuffer.hpp"
#include "SocketAddr.hpp"

namespace uv {

struct WriteInfo {
    static const int Disconnected = -1;
    int status;
    char *buf;
    unsigned long size;
};

class TcpCon;
class TcpSrv;
class ConnectionWrapper;

using TcpConnectionPtr = std::shared_ptr<TcpCon>;
using AfterWriteCallback = std::function<void(WriteInfo &)>;
using OnMessageCallback = std::function<void(TcpConnectionPtr _con, const char * _buf, ssize_t _len)>;
using OnCloseCallback = std::function<void(std::string &)>;
using CloseCompleteCallback = std::function<void(std::string &)>;

class TcpCon  {
private:
public:
    TcpCon();
    virtual ~TcpCon(){};
    virtual void onSocketClose() = 0;
    virtual void close(std::function<void(std::string &)> callback) = 0;
    virtual bool write(const char *buf, ssize_t size, AfterWriteCallback callback) = 0;
    virtual void writeInLoop(const char *buf, ssize_t size, AfterWriteCallback callback) = 0;
    virtual void setWrapper(std::shared_ptr<ConnectionWrapper> wrapper) = 0;
    virtual  std::shared_ptr<ConnectionWrapper> getWrapper() = 0;
    virtual  void set_msg_cbk(OnMessageCallback callback) = 0;
    virtual  void set_close_cbk(OnCloseCallback callback) = 0;
    virtual  void setConnectStatus(bool status) = 0;
    virtual  bool isConnected() = 0;
    virtual const std::string &Name() = 0;
    virtual PacketBufferPtr getPacketBuffer() = 0;
    virtual SocketAddr get_peer_addr() = 0;
};

class ConnectionWrapper : public std::enable_shared_from_this<ConnectionWrapper> {
public:
    ConnectionWrapper(std::shared_ptr<TcpCon> connection) : connection_(connection) {}
    ~ConnectionWrapper();
private:
    std::weak_ptr<TcpCon> connection_;
};
using ConnectionWrapperPtr = std::shared_ptr<ConnectionWrapper>;
} // namespace uv
#endif
