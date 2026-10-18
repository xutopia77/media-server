cmake_minimum_required(VERSION 3.7.1)

project(unit_tests)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add SSL support definition
add_definitions(-D_SUP_SSL_=1)

# Set paths
set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(LIB3RD_DIR ${SRC_DIR}/lib_3rd)

# Find GTest
set(GTEST_ROOT ${LIB3RD_DIR}/googletest)
if(EXISTS ${GTEST_ROOT})
    message(STATUS "Found GTest at: ${GTEST_ROOT}")
else()
    message(FATAL_ERROR "GTest not found at: ${GTEST_ROOT}")
    message(STATUS "Please build GTest first: ./run.sh build_3rd gtest")
endif()

# Source files
set(HTTP_SRC_FILES 
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/http/HttpCommon.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/http/Request.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/http/Response.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/http/HttpClient.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/http/HttpServer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/TcpCli.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/TcpSrv.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/TcpCon.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/TcpAcceptor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/EventLoop.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/SocketAddr.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/Async.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/CycleBuffer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/Packet.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/LogWriter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/GlobalConfig.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/SslCtx.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/Timer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/ListBuffer.cpp"
)

set(STUN_SRC_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/../net/stun/StunPkt.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../utils/ByteStream.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../utils/ByteCrypto.cpp"
)

set(WEBRTC_SRC_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/../net/webrtc/SdpAnalyze.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../net/webrtc/RtcMediaInfo.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../net/webrtc/SupportRtcInfo.cpp"
)

set(SIP_SRC_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/../net/sip/SipProxy.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../net/sip/HTTPDigest.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../net/sip/MD5.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/Udp.cpp"
)

set(MPEGTS_SRC_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/../format/mpegts/MpegtsMux.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../utils/DataBuffer.cpp"
)

set(TEST_SOURCES
    test_utils.cpp
    test_http.cpp
    test_eventloop.cpp
    test_main.cpp
    test_tcp.cpp
    test_stun_packet.cpp
    test_sdp_analyze.cpp
    test_rtc_media_info.cpp
    test_support_rtc_info.cpp
    test_ts_header.cpp
    test_ts_pat_pmt.cpp
    test_ts_pes.cpp
    test_adaptation_field.cpp
    test_mpegts_pub.cpp
    test_logger.cpp
    test_room.cpp
    test_sip_proto.cpp
    test_udp.cpp
    test_ssl_tcp.cpp
    test_timer.cpp
    ${HTTP_SRC_FILES}
    ${STUN_SRC_FILES}
    ${WEBRTC_SRC_FILES}
    ${SIP_SRC_FILES}
    ${MPEGTS_SRC_FILES}
)

# Create test executable
add_executable(unit_tests ${TEST_SOURCES})

# Target-specific include directories
target_include_directories(unit_tests PRIVATE
    ${GTEST_ROOT}/include
    ${LIB3RD_DIR}/libuv/include
    ${LIB3RD_DIR}/libsdptransform/include/sdptransform
    ${LIB3RD_DIR}/openssl/include
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_SOURCE_DIR}/../utils
    ${CMAKE_CURRENT_SOURCE_DIR}/../utils/av
    ${CMAKE_CURRENT_SOURCE_DIR}/../uvpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../uvpp/include/http
    ${CMAKE_CURRENT_SOURCE_DIR}/../net
    ${CMAKE_CURRENT_SOURCE_DIR}/../net/stun
    ${CMAKE_CURRENT_SOURCE_DIR}/../net/webrtc
    ${CMAKE_CURRENT_SOURCE_DIR}/../media
    ${CMAKE_CURRENT_SOURCE_DIR}/../format
    ${CMAKE_CURRENT_SOURCE_DIR}/../format/mpegts
)

# Test certificates for the SSL echo test (skipped when missing)
set(X_TEST_CERT_DIR "${SRC_DIR}/../bin/data/cert")

# Target-specific link directories
target_link_directories(unit_tests PRIVATE
    ${GTEST_ROOT}/lib
    ${LIB3RD_DIR}/libuv/lib
    ${LIB3RD_DIR}/libsdptransform/lib
    ${LIB3RD_DIR}/openssl/lib
    ${LIB3RD_DIR}/zlib/lib
)

# Link libraries
target_compile_definitions(unit_tests PRIVATE
    X_TEST_CERT_DIR="${X_TEST_CERT_DIR}"
)

target_link_libraries(unit_tests
    gtest
    gtest_main
    pthread
    z
    m
    uv
    ssl
    crypto
    sdptransform
)

IF (WIN32)
target_link_libraries(unit_tests
    ws2_32
    Dbghelp
    Userenv
    Iphlpapi
    bCrypt
    secur32
    crypt32
)
ENDIF ()

# Enable testing
enable_testing()

# Add test
add_test(NAME UnitTests COMMAND unit_tests)
