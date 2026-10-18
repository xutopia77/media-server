# Media Server 开发指南

## 目录

- [项目概述](#项目概述)
- [快速开始](#快速开始)
- [项目结构](#项目结构)
- [构建系统](#构建系统)
- [开发环境配置](#开发环境配置)
- [核心模块说明](#核心模块说明)
- [调试与测试](#调试与测试)
- [部署与发布](#部署与发布)
- [常见问题](#常见问题)

---

## 项目概述

Media Server 是一个基于 C++11 开发的高性能流媒体服务器，使用 libuv 作为底层网络库，支持跨平台运行（Linux/Windows）。

### 核心特性

- **多协议支持**：RTMP、WebRTC、HTTP-FLV、HLS
- **高性能设计**：基于 libuv 事件循环，异步非阻塞 I/O
- **跨平台**：支持 Linux 和 Windows 系统
- **模块化架构**：插件化设计，模块解耦
- **安全传输**：支持 SSL/TLS 加密，DTLS-SRTP

### 技术栈

| 技术 | 用途 |
|------|------|
| C++11 | 核心开发语言 |
| libuv | 异步 I/O 库 |
| FFmpeg | 音视频编解码 |
| OpenSSL | SSL/TLS 加密 |
| libsrtp | SRTP 加密 |
| Vue 3 + TypeScript | 前端界面 |

---

## 快速开始

### 环境要求

#### Linux 环境

```bash
# 必需工具
sudo apt-get update
sudo apt-get install -y build-essential cmake git pkg-config

# 可选工具（用于调试）
sudo apt-get install -y valgrind gdb
```

#### Windows 环境

- MINGW64 构建

### 一键构建

```bash
# 1. 克隆项目
git clone <repository-url>
cd media_server

# 2. 完整构建（首次构建推荐）
cd bin
./run.sh build_full # 自动下载依赖，构建所有模块

# 3. 运行服务器
./run.sh r
```

### 访问服务

```bash
# HTTP 访问
http://localhost:38080

# HTTPS 访问
https://localhost:38443

# RTMP 推流
ffmpeg -re -i test.mp4 -c copy -f flv rtmp://localhost:1935/live/stream

# RTMP 拉流
ffplay rtmp://localhost:1935/live/stream
```

---

## 项目结构

### 目录树

```
media_server/
├── bin/                    # 构建脚本和运行目录
│   ├── run.sh             # 主构建和运行脚本
│   ├── prj.sh             # 项目管理脚本
│   ├── data/              # 运行时数据
│   │   ├── www/           # Web 前端资源
│   │   ├── conf/          # 配置文件
│   │   ├── cert/          # SSL 证书
│   │   ├── in/            # 输入测试数据
│   │   └── out/           # 输出数据
│   └── log-app.log        # 运行日志
│
├── src/                    # 源代码目录
│   ├── apps/              # 应用程序入口
│   │   ├── main.cpp       # 主程序入口
│   │   └── CMakeLists.txt # 构建配置
│   │
│   ├── media/             # 媒体服务器核心
│   │   ├── media_server.cpp/hpp      # 服务器主类
│   │   ├── media_stream_manager.cpp  # 流管理器
│   │   └── StreamSrv.cpp/h           # WebRTC 服务
│   │
│   ├── net/               # 网络模块
│   │   ├── rtmp/          # RTMP 协议
│   │   ├── webrtc/        # WebRTC 协议
│   │   ├── httpflv/       # HTTP-FLV 协议
│   │   ├── httpapi/       # HTTP API 服务
│   │   ├── hls/           # HLS 切片
│   │   ├── sip/           # GB28181 SIP 信令
│   │   ├── websocket/     # WebSocket 服务
│   │   ├── stun/          # STUN 协议
│   │   └── rtprtcp/       # RTP/RTCP 协议
│   │
│   ├── uvpp/              # libuv C++ 封装库
│   │   ├── include/       # 头文件
│   │   │   ├── http/      # HTTP 相关
│   │   │   └── *.hpp      # 其他组件
│   │   └── *.cpp          # 实现文件
│   │
│   ├── format/            # 媒体格式处理
│   │   ├── flv/           # FLV 封装/解封装
│   │   ├── mpegts/        # TS/PS 封装/解封装
│   │   └── ogg/           # OGG 封装
│   │
│   ├── transcode/         # 转码模块
│   │
│   ├── fileOp/            # 文件操作
│   │   ├── FileDemux.cpp  # 文件解复用
│   │   └── Fileplay.cpp   # 文件播放
│   │
│   ├── utils/             # 工具类
│   │   ├── logger.hpp     # 日志系统
│   │   ├── config.cpp/hpp # 配置管理
│   │   ├── data_buffer.hpp# 数据缓冲区
│   │   └── av/            # 音视频工具
│   │
│   ├── lib/               # 第三方库源码
│   │   ├── cmdline/       # 命令行解析
│   │   └── xml/           # XML 解析
│   │
│   ├── 3rd/               # 第三方库构建脚本
│   │   ├── build_3rd.sh   # 构建脚本
│   │   └── *.tar.gz       # 第三方库源码包
│   │
│   ├── tests/             # 单元测试
│   │
│   ├── examples/          # 示例程序
│   │
│   └── CMakeLists.txt     # 根 CMake 配置
│
├── frontend_ui/            # 前端项目
│   ├── src/               # Vue 3 源码
│   ├── package.json       # npm 配置
│   └── vite.config.ts     # Vite 配置
│
├── doc/                    # 文档目录
│   ├── dev/               # 开发文档
│   └── about/             # 项目介绍
│
└── dist/                   # 发布包目录
```

### 核心文件说明

| 文件 | 说明 |
|------|------|
| `bin/run.sh` | 主构建和运行脚本，包含所有构建、运行、测试命令 |
| `bin/prj.sh` | 项目管理脚本，处理依赖拉取、Web 构建、打包发布 |
| `src/apps/main.cpp` | 程序主入口，初始化服务器 |
| `src/media/media_server.cpp` | 媒体服务器核心类，管理所有模块 |
| `src/net/httpapi/HttpApiSrv.cpp` | HTTP API 服务，处理 RESTful 请求 |
| `bin/data/conf/full.json` | 主配置文件 |

---

## 构建系统

### run.sh 命令详解

`run.sh` 是项目的核心构建和运行脚本，提供了完整的构建、测试、运行功能。

#### 主要命令

```bash
# 查看帮助
./run.sh -h
./run.sh --help

# ============================================
# 构建相关命令
# ============================================

# 完整构建（首次构建推荐）
# 会自动拉取依赖、构建第三方库、构建项目
./run.sh build_full

# 构建所有目标（release 模式）
./run.sh -b all

# 构建所有目标（debug 模式，启用 sanitizers）
./run.sh -b all debug

# 仅构建主程序
./run.sh -b app

# 仅构建工具程序
./run.sh -b app_tools

# 构建单元测试
./run.sh -b unit_tests

# 构建示例程序
./run.sh -b uvpp_app

# 清理构建
./run.sh clean
./run.sh -b clean

# 重新生成 CMake 配置
./run.sh -b cmake

# 更新 compile_commands.json（用于 IDE 代码补全）
./run.sh update_compile_json

# ============================================
# 第三方库管理
# ============================================

# 构建所有第三方库
./run.sh build_3rd --all

# 构建特定第三方库
./run.sh build_3rd gtest openssl ffmpeg

# 构建除指定库外的所有库
./run.sh build_3rd --skip boost ffmpeg

# 从远程仓库拉取第三方库
./run.sh pull_3rd

# ============================================
# 运行相关命令
# ============================================

# 运行主程序
./run.sh r

# 运行工具程序
./run.sh -r app_tools <tool_name>
./run.sh -r app_tools flv_demux

# 运行单元测试
./run.sh -r unit_tests
./run.sh -r unit_tests --gtest_filter=HttpClientServerTest.*

# 运行 RTMP 推流测试
./run.sh -r ffmpeg_publish
./run.sh -r rtmp_publish

# 运行 RTMP 拉流测试
./run.sh -r rtmp_play

# ============================================
# Web 前端相关
# ============================================

# 构建 Web 前端
./run.sh web

# ============================================
# 其他命令
# ============================================

# 运行媒体工具
./run.sh -m whip
./run.sh -m whep
./run.sh -m mpegtsdump
./run.sh -m tsdemux
./run.sh -m flvdump

# 构建 Docker 镜像
./run.sh build_img
```

### prj.sh 命令详解

`prj.sh` 主要用于项目管理和发布。

```bash
# 查看帮助
./prj.sh -h

# ============================================
# 依赖管理
# ============================================

# 拉取项目依赖（媒体数据和第三方库）
./prj.sh pull-dep

# 推送媒体源数据
./prj.sh push

# ============================================
# Web 前端
# ============================================

# 构建并打包 Web 资源
./prj.sh web

# ============================================
# 发布打包
# ============================================

# 打包发布版本（默认版本 1.0.0）
./prj.sh pack

# 打包指定版本
./prj.sh pack 2.0.0

# 查看打包帮助
./prj.sh pack -h
```

### 构建模式

项目支持两种构建模式：

#### Debug 模式（开发调试）

```bash
./run.sh -b all debug
```

特点：
- 启用调试符号（-g）
- 启用 AddressSanitizer 和 LeakSanitizer
- 禁用优化
- 便于调试和内存泄漏检测

#### Release 模式（生产发布）

```bash
./run.sh -b all
# 或
./run.sh -b all release
```

特点：
- 启用优化
- 去除调试符号（strip）
- 更小的二进制文件
- 更快的运行速度

### CMake 配置选项

在 `src/apps/CMakeLists.txt` 中定义了以下构建选项：

```cmake
# 控制是否为发布版本
option(APP_RELEASE "Enable APP_RELEASE macro" OFF)

# 控制是否启用 GB28181 功能
option(X_SUP_GB "Enable GB28181 support" OFF)

# 控制是否启用 sanitizers（仅 debug 模式）
option(ENABLE_SANITIZERS "Enable leak and address sanitizers" OFF)
```

使用方法：

```bash
# 启用 GB28181 功能
cmake -DX_SUP_GB=ON ..

# 启用 sanitizers
cmake -DENABLE_SANITIZERS=ON ..
```

---

## 核心模块说明

### 1. 媒体服务器核心 (MediaSrv)

**位置**：`src/media/media_server.cpp`

**功能**：
- 管理所有协议模块的生命周期
- 协调各模块之间的交互
- 处理配置加载和初始化

**关键类**：

```cpp
class MediaSrv {
public:
    bool init(const std::string& configFile);
    void run();
    void stop();
    
private:
    std::shared_ptr<RtmpServer> m_rtmpSrv;
    std::shared_ptr<WebRtcSrv> m_webrtc_srv;
    std::shared_ptr<HttpApiSrv> m_httpApiSrv;
    // ... 其他模块
};
```

### 2. RTMP 模块

**位置**：`src/net/rtmp/`

**功能**：
- RTMP 推流/拉流服务
- GOP 缓存
- RTMP Relay

**关键端口**：1935

**使用示例**：

```bash
# 推流
ffmpeg -re -i test.mp4 -c copy -f flv rtmp://localhost:1935/live/stream

# 拉流
ffplay rtmp://localhost:1935/live/stream
```

### 3. WebRTC 模块

**位置**：`src/net/webrtc/`

**功能**：
- WebRTC 推流/拉流
- DTLS-SRTP 加密
- WHIP/WHEP 协议支持
- RTMP 与 WebRTC 互转

**关键端口**：7000 (UDP)

**关键组件**：
- `RoomSrv`：房间服务
- `webrtc_session`：WebRTC 会话
- `rtc_dtls`：DTLS 握手
- `rtmp2rtc`：RTMP 转 WebRTC
- `rtc2rtmp`：WebRTC 转 RTMP

### 4. HTTP-FLV 模块

**位置**：`src/net/httpflv/`

**功能**：
- HTTP-FLV 低延迟直播
- 支持 HTTP 和 HTTPS
- CORS 支持

**关键端口**：8090 (HTTP), 8453 (HTTPS)

**使用示例**：

```bash
# 使用 ffplay 播放
ffplay http://localhost:8090/live/stream.flv

# 使用 flv.js 播放
http://localhost:8090/live/stream.flv
```

### 5. HTTP API 模块

**位置**：`src/net/httpapi/HttpApiSrv.cpp`

**功能**：
- RESTful API
- Web 管理界面
- WHIP/WHEP 端点
- SSE 事件推送

**关键端口**：38080 (HTTP), 38443 (HTTPS)

**主要 API**：

```
GET  /api/v1/sys_info           # 获取系统信息
GET  /api/v1/sse                # SSE 事件流
POST /api/v1/whip               # WHIP 推流端点
GET  /api/v1/whep               # WHEP 拉流端点
```

### 7. HLS 模块

**位置**：`src/net/hls/`

**功能**：
- HLS 切片生成
- M3U8 播放列表管理
- TS 分片

### 8. 格式处理模块

**位置**：`src/format/`

**子模块**：
- `flv/`：FLV 封装/解封装
- `mpegts/`：TS/PS 封装/解封装
- `ogg/`：OGG 封装

---

## 调试与测试

### 调试方法

#### 1. 使用 GDB

```bash
# 构建 debug 版本
./run.sh -b all debug

# 使用 GDB 调试
cd bin
gdb ./app
(gdb) run -c ./data/conf/full.json
```

#### 2. 使用 AddressSanitizer

Debug 模式默认启用 AddressSanitizer 和 LeakSanitizer：

```bash
# 构建 debug 版本
./run.sh -b all debug

# 运行程序，自动检测内存问题
./run.sh r
```

检测到的问题会在日志中显示，包括：
- 内存泄漏
- 越界访问
- 使用已释放的内存
- 双重释放

#### 3. 使用 Valgrind

```bash
# 安装 valgrind
sudo apt-get install valgrind

# 运行内存检测
valgrind --leak-check=full --show-leak-kinds=all ./app -c ./data/conf/full.json
```

### 单元测试

#### 运行测试

```bash
# 构建测试
./run.sh -b unit_tests debug

# 运行所有测试
./run.sh -r unit_tests

# 运行特定测试
./run.sh -r unit_tests --gtest_filter=HttpClientServerTest.*

# 运行匹配模式的测试
./run.sh -r unit_tests --gtest_filter=Http*
```

#### 编写测试

测试文件位于 `src/tests/`，使用 Google Test 框架：

```cpp
#include <gtest/gtest.h>

TEST(MyTest, TestFunction) {
    EXPECT_EQ(1 + 1, 2);
}
```

### 性能分析

#### 使用 perf

```bash
# 安装 perf
sudo apt-get install linux-tools-common linux-tools-generic

# 性能分析
perf record -g ./app -c ./data/conf/full.json
perf report
```

#### 使用火焰图

```bash
# 生成火焰图
perf script | stackcollapse-perf.pl | flamegraph.pl > flame.svg
```

---

## 部署与发布

### 打包发布

#### 1. 构建发布版本

```bash
# 构建后端（release 模式）
./run.sh -b all release

# 构建前端
./run.sh web
```

#### 2. 打包

```bash
# 打包（默认版本 1.0.0）
./prj.sh pack

# 打包指定版本
./prj.sh pack 2.0.0
```

打包后的文件位于 `dist/` 目录：

```
dist/
├── media_server_1.0.0_linux_x86_64/
│   ├── app                    # 主程序
│   └── data/
│       ├── www/               # Web 前端
│       ├── conf/              # 配置文件
│       └── cert/              # SSL 证书
└── media_server_1.0.0_linux_x86_64.tar.gz
```

#### 3. 部署

```bash
# 解压
tar -xzf media_server_1.0.0_linux_x86_64.tar.gz
cd media_server_1.0.0_linux_x86_64

# 运行
./app -c ./data/conf/full.json
```

### Docker 部署

#### 构建 Docker 镜像

```bash
# 准备源码
./run.sh build_img

# 构建镜像
cd docker_src
docker build -t media_server:v1.0 .
```

#### 运行 Docker 容器

```bash
docker run -d \
  --name media_server \
  -p 1935:1935 \
  -p 7000:7000/udp \
  -p 8090:8090 \
  -p 38080:38080 \
  -p 38443:38443 \
  media_server:v1.0
```

### 配置文件

主配置文件：`bin/data/conf/full.json`

```ini
[log]
level=info
log_file=log-app.log
b_console=1

[rtmp]
enable=1
port=1935
gop_cache=1

[httpflv]
enable=1
ssl=0
port=8090

[httpapi]
enable=1
ssl=1
cert_file=./data/cert/server-cert.pem
key_file=./data/cert/server-key.pem
port=38080

[webrtc]
enable=1
tls_key=./data/cert/server-key.pem
tls_cert=./data/cert/server-cert.pem
webrtc_udp=7000
candidate_ip=
rtmp2rtc=1
rtc2rtmp=1
```

---

## 常见问题

### 1. 构建问题

#### Q: 第三方库构建失败？

**A:** 检查是否安装了必要的构建工具：

```bash
sudo apt-get install build-essential cmake pkg-config autoconf automake libtool
```

#### Q: 找不到 OpenSSL？

**A:** 安装 OpenSSL 开发包：

```bash
sudo apt-get install libssl-dev
```

#### Q: CMake 版本过低？

**A:** 升级 CMake：

```bash
# Ubuntu 20.04+
sudo apt-get install cmake

# 或从源码安装
wget https://github.com/Kitware/CMake/releases/download/v3.25.0/cmake-3.25.0-linux-x86_64.sh
chmod +x cmake-3.25.0-linux-x86_64.sh
sudo ./cmake-3.25.0-linux-x86_64.sh --prefix=/usr/local
```

### 2. 运行问题

#### Q: 端口被占用？

**A:** 检查并释放端口：

```bash
# 查看端口占用
sudo netstat -tunlp | grep 1935

# 杀死占用进程
sudo kill -9 <PID>
```

#### Q: SSL 证书错误？

**A:** 检查证书文件路径和权限：

```bash
# 检查证书文件
ls -la bin/data/cert/

# 生成自签名证书
cd bin/data/cert
openssl req -x509 -newkey rsa:4096 -keyout server-key.pem -out server-cert.pem -days 365 -nodes
```

#### Q: WebRTC 连接失败？

**A:** 检查防火墙和 candidate IP 配置：

```ini
[webrtc]
candidate_ip=192.168.1.100  # 设置为实际 IP
```

```bash
# 开放 UDP 端口
sudo ufw allow 7000/udp
```

### 3. 性能问题

#### Q: CPU 占用过高？

**A:** 
1. 检查日志级别，避免使用 trace 级别
2. 检查是否有大量连接
3. 使用 perf 分析热点

#### Q: 内存占用过高？

**A:**
1. 检查 GOP 缓存配置
2. 检查是否有内存泄漏（使用 debug 模式）
3. 调整缓冲区大小

### 4. 开发问题

#### Q: IDE 代码补全不工作？

**A:** 更新 `compile_commands.json`：

```bash
./run.sh update_compile_json
```

#### Q: 如何添加新模块？

**A:**
1. 在 `src/net/` 下创建模块目录
2. 在 `src/apps/CMakeLists.txt` 中添加源文件
3. 在 `media_server.cpp` 中集成模块

---

## 开发流程建议

### 1. 新功能开发流程

```bash
# 1. 创建功能分支
git checkout -b feature/new-feature

# 2. 开发和测试
./run.sh -b all debug
./run.sh r

# 3. 运行单元测试
./run.sh -r unit_tests

# 4. 代码格式化和检查
# (使用 IDE 或工具)

# 5. 提交代码
git add .
git commit -m "Add new feature: description"
git push origin feature/new-feature
```

### 2. Bug 修复流程

```bash
# 1. 创建修复分支
git checkout -b fix/bug-name

# 2. 使用 debug 模式定位问题
./run.sh -b all debug
./run.sh r

# 3. 修复并测试
# ...

# 4. 提交修复
git commit -m "Fix: description of the fix"
```

### 3. 发布流程

```bash
# 1. 更新版本号
# 编辑配置文件

# 2. 完整测试
./run.sh -b all release
./run.sh r
# 进行全面测试

# 3. 构建前端
./run.sh web

# 4. 打包
./prj.sh pack 1.0.0

# 5. 发布
# 上传 dist/media_server_1.0.0_linux_x86_64.tar.gz
```

---

## 参考资源

### 官方文档

- [libuv 文档](http://docs.libuv.org/)
- [FFmpeg 文档](https://ffmpeg.org/documentation.html)
- [OpenSSL 文档](https://www.openssl.org/docs/)
- [WebRTC 标准](https://www.w3.org/TR/webrtc/)

### 相关协议

- [RTMP 规范](https://www.adobe.com/devnet/rtmp.html)
- [HTTP-FLV](https://github.com/ossrs/srs/wiki/v1_CN_DeliveryHttpFlv)

---

## 贡献指南

1. Fork 项目
2. 创建功能分支
3. 提交代码
4. 创建 Pull Request

---

## 许可证

请查看项目根目录的 LICENSE 文件。

---

**最后更新**: 2024-04-25

**维护者**: Media Server Team
