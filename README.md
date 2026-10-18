# Media Server Development Guide

## Table of Contents

- [Project Overview](#project-overview)
- [Quick Start](#quick-start)
- [Project Structure](#project-structure)
- [Build System](#build-system)
- [Development Environment Setup](#development-environment-setup)
- [Core Modules](#core-modules)
- [Debugging and Testing](#debugging-and-testing)
- [Deployment and Release](#deployment-and-release)
- [FAQ](#faq)

---

## Project Overview

Media Server is a high-performance streaming media server developed in C++11, using libuv as the underlying network library, and supports cross-platform operation (Linux/Windows).

### Core Features

- **Multi-protocol Support**: RTMP, WebRTC, HTTP-FLV, HLS
- **High-performance Design**: Based on libuv event loop, asynchronous non-blocking I/O
- **Cross-platform**: Supports Linux and Windows systems
- **Modular Architecture**: Plugin-based design, decoupled modules
- **Secure Transmission**: Supports SSL/TLS encryption, DTLS-SRTP

### Tech Stack

| Technology | Purpose |
|------|------|
| C++11 | Core development language |
| libuv | Asynchronous I/O library |
| FFmpeg | Audio/video codec |
| OpenSSL | SSL/TLS encryption |
| libsrtp | SRTP encryption |
| Vue 3 + TypeScript | Frontend UI |

---

## Quick Start

### Environment Requirements

#### Linux Environment

```bash
# Required tools
sudo apt-get update
sudo apt-get install -y build-essential cmake git pkg-config

# Optional tools (for debugging)
sudo apt-get install -y valgrind gdb
```

#### Windows Environment

- MINGW64 build

### One-click Build

```bash
# 1. Clone the project
git clone <repository-url>
cd media_server

# 2. Full build (recommended for first-time build)
cd bin
./run.sh build_full # Automatically download dependencies, build all modules

# 3. Run the server
./run.sh r
```

### Access Services

```bash
# HTTP access
http://localhost:38080

# HTTPS access
https://localhost:38443

# RTMP push
ffmpeg -re -i test.mp4 -c copy -f flv rtmp://localhost:1935/live/stream

# RTMP pull
ffplay rtmp://localhost:1935/live/stream
```

---

## Project Structure

### Directory Tree

```
media_server/
├── bin/                    # Build scripts and runtime directory
│   ├── run.sh             # Main build and run script
│   ├── prj.sh             # Project management script
│   ├── data/              # Runtime data
│   │   ├── www/           # Web frontend assets
│   │   ├── conf/          # Configuration files
│   │   ├── cert/          # SSL certificates
│   │   ├── in/            # Input test data
│   │   └── out/           # Output data
│   └── log-app.log        # Runtime logs
│
├── src/                    # Source code directory
│   ├── apps/              # Application entry point
│   │   ├── main.cpp       # Main program entry
│   │   └── CMakeLists.txt # Build configuration
│   │
│   ├── media/             # Media server core
│   │   ├── media_server.cpp/hpp      # Server main class
│   │   ├── media_stream_manager.cpp  # Stream manager
│   │   └── StreamSrv.cpp/h           # WebRTC service
│   │
│   ├── net/               # Network module
│   │   ├── rtmp/          # RTMP protocol
│   │   ├── webrtc/        # WebRTC protocol
│   │   ├── httpflv/       # HTTP-FLV protocol
│   │   ├── httpapi/       # HTTP API service
│   │   ├── hls/           # HLS slicing
│   │   ├── sip/           # GB28181 SIP signaling
│   │   ├── websocket/     # WebSocket service
│   │   ├── stun/          # STUN protocol
│   │   └── rtprtcp/       # RTP/RTCP protocol
│   │
│   ├── uvpp/              # libuv C++ wrapper library
│   │   ├── include/       # Header files
│   │   │   ├── http/      # HTTP related
│   │   │   └── *.hpp      # Other components
│   │   └── *.cpp          # Implementation files
│   │
│   ├── format/            # Media format processing
│   │   ├── flv/           # FLV mux/demux
│   │   ├── mpegts/        # TS/PS mux/demux
│   │   └── ogg/           # OGG mux
│   │
│   ├── transcode/         # Transcoding module
│   │
│   ├── fileOp/            # File operations
│   │   ├── FileDemux.cpp  # File demuxing
│   │   └── Fileplay.cpp   # File playback
│   │
│   ├── utils/             # Utility classes
│   │   ├── logger.hpp     # Logging system
│   │   ├── config.cpp/hpp # Configuration management
│   │   ├── data_buffer.hpp# Data buffer
│   │   └── av/            # Audio/video utilities
│   │
│   ├── lib/               # Third-party library source code
│   │   ├── cmdline/       # Command-line parsing
│   │   └── xml/           # XML parsing
│   │
│   ├── 3rd/               # Third-party library build scripts
│   │   ├── build_3rd.sh   # Build script
│   │   └── *.tar.gz       # Third-party library source packages
│   │
│   ├── tests/             # Unit tests
│   │
│   ├── examples/          # Example programs
│   │
│   └── CMakeLists.txt     # Root CMake configuration
│
├── frontend_ui/            # Frontend project
│   ├── src/               # Vue 3 source code
│   ├── package.json       # npm configuration
│   └── vite.config.ts     # Vite configuration
│
├── doc/                    # Documentation directory
│   ├── dev/               # Development docs
│   └── about/             # Project introduction
│
└── dist/                   # Release package directory
```

### Core Files Description

| File | Description |
|------|------|
| `bin/run.sh` | Main build and run script, contains all build, run, test commands |
| `bin/prj.sh` | Project management script, handles dependency pulling, Web building, packaging and release |
| `src/apps/main.cpp` | Program main entry, initializes the server |
| `src/media/media_server.cpp` | Media server core class, manages all modules |
| `src/net/httpapi/HttpApiSrv.cpp` | HTTP API service, handles RESTful requests |
| `bin/data/conf/full.json` | Main configuration file |

---

## Build System

### run.sh Command Details

`run.sh` is the core build and run script of the project, providing complete build, test, and run functions.

#### Main Commands

```bash
# View help
./run.sh -h
./run.sh --help

# ============================================
# Build-related commands
# ============================================

# Full build (recommended for first-time build)
# Automatically pulls dependencies, builds third-party libraries, builds the project
./run.sh build_full

# Build all targets (release mode)
./run.sh -b all

# Build all targets (debug mode, enables sanitizers)
./run.sh -b all debug

# Build main program only
./run.sh -b app

# Build tools only
./run.sh -b app_tools

# Build unit tests
./run.sh -b unit_tests

# Build example programs
./run.sh -b uvpp_app

# Clean build
./run.sh clean
./run.sh -b clean

# Regenerate CMake configuration
./run.sh -b cmake

# Update compile_commands.json (for IDE code completion)
./run.sh update_compile_json

# ============================================
# Third-party library management
# ============================================

# Build all third-party libraries
./run.sh build_3rd --all

# Build specific third-party libraries
./run.sh build_3rd gtest openssl ffmpeg

# Build all libraries except the specified ones
./run.sh build_3rd --skip boost ffmpeg

# Pull third-party libraries from remote repository
./run.sh pull_3rd

# ============================================
# Run-related commands
# ============================================

# Run main program
./run.sh r

# Run tools
./run.sh -r app_tools <tool_name>
./run.sh -r app_tools flv_demux

# Run unit tests
./run.sh -r unit_tests
./run.sh -r unit_tests --gtest_filter=HttpClientServerTest.*

# Run RTMP push test
./run.sh -r ffmpeg_publish
./run.sh -r rtmp_publish

# Run RTMP pull test
./run.sh -r rtmp_play

# ============================================
# Web frontend related
# ============================================

# Build Web frontend
./run.sh web

# ============================================
# Other commands
# ============================================

# Run media tools
./run.sh -m whip
./run.sh -m whep
./run.sh -m mpegtsdump
./run.sh -m tsdemux
./run.sh -m flvdump

# Build Docker image
./run.sh build_img
```

### prj.sh Command Details

`prj.sh` is mainly used for project management and release.

```bash
# View help
./prj.sh -h

# ============================================
# Dependency management
# ============================================

# Pull project dependencies (media data and third-party libraries)
./prj.sh pull-dep

# Push media source data
./prj.sh push

# ============================================
# Web frontend
# ============================================

# Build and package Web assets
./prj.sh web

# ============================================
# Release packaging
# ============================================

# Package release version (default version 1.0.0)
./prj.sh pack

# Package specified version
./prj.sh pack 2.0.0

# View packaging help
./prj.sh pack -h
```

### Build Modes

The project supports two build modes:

#### Debug Mode (Development and Debugging)

```bash
./run.sh -b all debug
```

Features:
- Enables debug symbols (-g)
- Enables AddressSanitizer and LeakSanitizer
- Disables optimization
- Facilitates debugging and memory leak detection

#### Release Mode (Production Release)

```bash
./run.sh -b all
# or
./run.sh -b all release
```

Features:
- Enables optimization
- Removes debug symbols (strip)
- Smaller binary size
- Faster runtime speed

### CMake Configuration Options

The following build options are defined in `src/apps/CMakeLists.txt`:

```cmake
# Controls whether it is a release build
option(APP_RELEASE "Enable APP_RELEASE macro" OFF)

# Controls whether to enable GB28181 functionality
option(X_SUP_GB "Enable GB28181 support" OFF)

# Controls whether to enable sanitizers (debug mode only)
option(ENABLE_SANITIZERS "Enable leak and address sanitizers" OFF)
```

Usage:

```bash
# Enable GB28181 functionality
cmake -DX_SUP_GB=ON ..

# Enable sanitizers
cmake -DENABLE_SANITIZERS=ON ..
```

---

## Core Modules

### 1. Media Server Core (MediaSrv)

**Location**: `src/media/media_server.cpp`

**Features**:
- Manages the lifecycle of all protocol modules
- Coordinates interactions between modules
- Handles configuration loading and initialization

**Key Classes**:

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
    // ... other modules
};
```

### 2. RTMP Module

**Location**: `src/net/rtmp/`

**Features**:
- RTMP push/pull streaming service
- GOP cache
- RTMP Relay

**Key Port**: 1935

**Usage Example**:

```bash
# Push stream
ffmpeg -re -i test.mp4 -c copy -f flv rtmp://localhost:1935/live/stream

# Pull stream
ffplay rtmp://localhost:1935/live/stream
```

### 3. WebRTC Module

**Location**: `src/net/webrtc/`

**Features**:
- WebRTC push/pull streaming
- DTLS-SRTP encryption
- WHIP/WHEP protocol support
- RTMP and WebRTC interconversion

**Key Port**: 7000 (UDP)

**Key Components**:
- `RoomSrv`: Room service
- `webrtc_session`: WebRTC session
- `rtc_dtls`: DTLS handshake
- `rtmp2rtc`: RTMP to WebRTC
- `rtc2rtmp`: WebRTC to RTMP

### 4. HTTP-FLV Module

**Location**: `src/net/httpflv/`

**Features**:
- HTTP-FLV low-latency live streaming
- Supports HTTP and HTTPS
- CORS support

**Key Ports**: 8090 (HTTP), 8453 (HTTPS)

**Usage Example**:

```bash
# Play with ffplay
ffplay http://localhost:8090/live/stream.flv

# Play with flv.js
http://localhost:8090/live/stream.flv
```

### 5. HTTP API Module

**Location**: `src/net/httpapi/HttpApiSrv.cpp`

**Features**:
- RESTful API
- Web management interface
- WHIP/WHEP endpoints
- SSE event push

**Key Ports**: 38080 (HTTP), 38443 (HTTPS)

**Main APIs**:

```
GET  /api/v1/sys_info           # Get system information
GET  /api/v1/sse                # SSE event stream
POST /api/v1/whip               # WHIP push endpoint
GET  /api/v1/whep               # WHEP pull endpoint
```

### 6. HLS Module

**Location**: `src/net/hls/`

**Features**:
- HLS segment generation
- M3U8 playlist management
- TS segments

### 7. Format Processing Module

**Location**: `src/format/`

**Sub-modules**:
- `flv/`: FLV mux/demux
- `mpegts/`: TS/PS mux/demux
- `ogg/`: OGG mux

---

## Debugging and Testing

### Debugging Methods

#### 1. Using GDB

```bash
# Build debug version
./run.sh -b all debug

# Debug with GDB
cd bin
gdb ./app
(gdb) run -c ./data/conf/full.json
```

#### 2. Using AddressSanitizer

Debug mode enables AddressSanitizer and LeakSanitizer by default:

```bash
# Build debug version
./run.sh -b all debug

# Run the program to automatically detect memory issues
./run.sh r
```

Detected issues will be displayed in the logs, including:
- Memory leaks
- Out-of-bounds access
- Use-after-free
- Double free

#### 3. Using Valgrind

```bash
# Install valgrind
sudo apt-get install valgrind

# Run memory check
valgrind --leak-check=full --show-leak-kinds=all ./app -c ./data/conf/full.json
```

### Unit Tests

#### Running Tests

```bash
# Build tests
./run.sh -b unit_tests debug

# Run all tests
./run.sh -r unit_tests

# Run a specific test
./run.sh -r unit_tests --gtest_filter=HttpClientServerTest.*

# Run tests matching a pattern
./run.sh -r unit_tests --gtest_filter=Http*
```

#### Writing Tests

Test files are located in `src/tests/`, using the Google Test framework:

```cpp
#include <gtest/gtest.h>

TEST(MyTest, TestFunction) {
    EXPECT_EQ(1 + 1, 2);
}
```

### Performance Profiling

#### Using perf

```bash
# Install perf
sudo apt-get install linux-tools-common linux-tools-generic

# Performance profiling
perf record -g ./app -c ./data/conf/full.json
perf report
```

#### Using Flame Graphs

```bash
# Generate flame graph
perf script | stackcollapse-perf.pl | flamegraph.pl > flame.svg
```

---

## Deployment and Release

### Packaging and Release

#### 1. Build Release Version

```bash
# Build backend (release mode)
./run.sh -b all release

# Build frontend
./run.sh web
```

#### 2. Packaging

```bash
# Package (default version 1.0.0)
./prj.sh pack

# Package specified version
./prj.sh pack 2.0.0
```

The packaged files are located in the `dist/` directory:

```
dist/
├── media_server_1.0.0_linux_x86_64/
│   ├── app                    # Main program
│   └── data/
│       ├── www/               # Web frontend
│       ├── conf/              # Configuration files
│       └── cert/              # SSL certificates
└── media_server_1.0.0_linux_x86_64.tar.gz
```

#### 3. Deployment

```bash
# Extract
tar -xzf media_server_1.0.0_linux_x86_64.tar.gz
cd media_server_1.0.0_linux_x86_64

# Run
./app -c ./data/conf/full.json
```

### Docker Deployment

#### Build Docker Image

```bash
# Prepare source code
./run.sh build_img

# Build image
cd docker_src
docker build -t media_server:v1.0 .
```

#### Run Docker Container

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

### Configuration File

Main configuration file: `bin/data/conf/full.json`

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

## FAQ

### 1. Build Issues

#### Q: Third-party library build failed?

**A:** Check if the necessary build tools are installed:

```bash
sudo apt-get install build-essential cmake pkg-config autoconf automake libtool
```

#### Q: Cannot find OpenSSL?

**A:** Install the OpenSSL development package:

```bash
sudo apt-get install libssl-dev
```

#### Q: CMake version is too low?

**A:** Upgrade CMake:

```bash
# Ubuntu 20.04+
sudo apt-get install cmake

# Or install from source
wget https://github.com/Kitware/CMake/releases/download/v3.25.0/cmake-3.25.0-linux-x86_64.sh
chmod +x cmake-3.25.0-linux-x86_64.sh
sudo ./cmake-3.25.0-linux-x86_64.sh --prefix=/usr/local
```

### 2. Runtime Issues

#### Q: Port is already in use?

**A:** Check and free the port:

```bash
# Check port usage
sudo netstat -tunlp | grep 1935

# Kill the occupying process
sudo kill -9 <PID>
```

#### Q: SSL certificate error?

**A:** Check the certificate file path and permissions:

```bash
# Check certificate files
ls -la bin/data/cert/

# Generate a self-signed certificate
cd bin/data/cert
openssl req -x509 -newkey rsa:4096 -keyout server-key.pem -out server-cert.pem -days 365 -nodes
```

#### Q: WebRTC connection failed?

**A:** Check the firewall and candidate IP configuration:

```ini
[webrtc]
candidate_ip=192.168.1.100  # Set to actual IP
```

```bash
# Open UDP port
sudo ufw allow 7000/udp
```

### 3. Performance Issues

#### Q: High CPU usage?

**A:** 
1. Check the log level to avoid using trace level
2. Check if there are a large number of connections
3. Use perf to analyze hotspots

#### Q: High memory usage?

**A:**
1. Check the GOP cache configuration
2. Check for memory leaks (use debug mode)
3. Adjust buffer sizes

### 4. Development Issues

#### Q: IDE code completion is not working?

**A:** Update `compile_commands.json`:

```bash
./run.sh update_compile_json
```

#### Q: How to add a new module?

**A:**
1. Create a module directory under `src/net/`
2. Add source files in `src/apps/CMakeLists.txt`
3. Integrate the module in `media_server.cpp`

---

## Development Workflow Suggestions

### 1. New Feature Development Workflow

```bash
# 1. Create a feature branch
git checkout -b feature/new-feature

# 2. Development and testing
./run.sh -b all debug
./run.sh r

# 3. Run unit tests
./run.sh -r unit_tests

# 4. Code formatting and checking
# (Use IDE or tools)

# 5. Commit code
git add .
git commit -m "Add new feature: description"
git push origin feature/new-feature
```

### 2. Bug Fixing Workflow

```bash
# 1. Create a fix branch
git checkout -b fix/bug-name

# 2. Use debug mode to locate the problem
./run.sh -b all debug
./run.sh r

# 3. Fix and test
# ...

# 4. Commit the fix
git commit -m "Fix: description of the fix"
```

### 3. Release Workflow

```bash
# 1. Update version number
# Edit the configuration file

# 2. Full test
./run.sh -b all release
./run.sh r
# Conduct comprehensive testing

# 3. Build frontend
./run.sh web

# 4. Package
./prj.sh pack 1.0.0

# 5. Release
# Upload dist/media_server_1.0.0_linux_x86_64.tar.gz
```

---

## Reference Resources

### Official Documentation

- [libuv Documentation](http://docs.libuv.org/)
- [FFmpeg Documentation](https://ffmpeg.org/documentation.html)
- [OpenSSL Documentation](https://www.openssl.org/docs/)
- [WebRTC Standard](https://www.w3.org/TR/webrtc/)

### Related Protocols

- [RTMP Specification](https://www.adobe.com/devnet/rtmp.html)
- [HTTP-FLV](https://github.com/ossrs/srs/wiki/v1_CN_DeliveryHttpFlv)

---

## Contribution Guide

1. Fork the project
2. Create a feature branch
3. Commit code
4. Create a Pull Request

---

## License

Please refer to the LICENSE file in the project root directory.

---

**Last Updated**: 2024-04-25

**Maintainer**: Media Server Team
