cmake_minimum_required(VERSION 3.7.1)
project(app)

set(CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} -std=c++11 -g -Wno-deprecated -Wno-deprecated-declarations -Wno-reorder -Wall -fexceptions -frtti -D__STDC_FORMAT_MACROS -fPIC")
set(CMAKE_CXX_STANDARD 11)

option(APP_RELEASE "Enable APP_RELEASE macro" OFF)
if(APP_RELEASE)
    add_definitions(-DAPP_RELEASE)
endif()
message(STATUS "APP_RELEASE option is ${APP_RELEASE}")

option(X_SUP_GB "Enable GB28181 support" ON)
if(X_SUP_GB)
    add_definitions(-D_X_SUP_GB_=1)
endif()
message(STATUS "X_SUP_GB option is ${X_SUP_GB}")

option(ENABLE_SANITIZERS "Enable leak and address sanitizers (debug only)" OFF)
if(ENABLE_SANITIZERS AND UNIX)
    message(STATUS "Sanitizers enabled: leak, address")
    set(CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} -fsanitize=leak -fsanitize=address -fno-omit-frame-pointer")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=leak -fsanitize=address")
elseif(ENABLE_SANITIZERS)
    message(WARNING "Sanitizers are only supported on UNIX systems")
endif()

# Generate version.h from the repo VERSION file and git state at configure
# time. The generated header lives in the build tree and is not committed.
set(APP_VERSION "0.0.0-unknown")
set(APP_GIT_HASH "unknown")
find_package(Git QUIET)
execute_process(
    COMMAND ${GIT_EXECUTABLE} rev-parse --show-toplevel
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE APP_GIT_ROOT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE APP_GIT_ROOT_RESULT
)
if(NOT APP_GIT_ROOT_RESULT EQUAL 0)
    # fallback to the known repo layout (src/apps -> repo root)
    get_filename_component(APP_GIT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
endif()
if(EXISTS "${APP_GIT_ROOT}/VERSION")
    file(READ "${APP_GIT_ROOT}/VERSION" APP_VERSION)
    string(STRIP "${APP_VERSION}" APP_VERSION)
endif()
if(Git_FOUND)
    execute_process(
        COMMAND ${GIT_EXECUTABLE} -C "${APP_GIT_ROOT}" rev-parse --short HEAD
        OUTPUT_VARIABLE APP_GIT_HASH
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE APP_GIT_HASH_RESULT
    )
    if(APP_GIT_HASH_RESULT EQUAL 0)
        execute_process(
            COMMAND ${GIT_EXECUTABLE} -C "${APP_GIT_ROOT}" status --porcelain --untracked-files=no
            OUTPUT_VARIABLE APP_GIT_DIRTY
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        if(NOT "${APP_GIT_DIRTY}" STREQUAL "")
            string(APPEND APP_GIT_HASH "-dirty")
        endif()
    else()
        set(APP_GIT_HASH "unknown")
    endif()
endif()
string(TIMESTAMP APP_BUILD_TIME "%Y-%m-%dT%H:%M:%SZ" UTC)
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/version.h
)
message(STATUS "app version: ${APP_VERSION} (git:${APP_GIT_HASH}, built ${APP_BUILD_TIME})")

message(STATUS "CMAKE_HOST_SYSTEM_NAME: ${CMAKE_HOST_SYSTEM_NAME}")
message(STATUS "CMAKE_SYSTEM_NAME: ${CMAKE_SYSTEM_NAME}")
message(STATUS "UNIX: ${UNIX}")
message(STATUS "WIN32: ${WIN32}")
message(STATUS "APPLE: ${APPLE}")

set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(LIB3RD_DIR ${SRC_DIR}/lib_3rd)
set(LIB_DIR ${CMAKE_CURRENT_BINARY_DIR})

add_definitions(-D_SUP_SSL_=1)
add_definitions(-D_TS_USE_CUSTOM_=1)
add_definitions(-D_USE_CUSTOM_FLV_=1)


#IF (UNIX)
#target_link_libraries(mpegts_mux_demo pthread dl z m ssl crypto boost_thread boost_system)
#ELSEIF (WIN32)
#target_link_libraries(mpegts_mux_demo pthread rt dl z m ssl crypto boost_thread boost_system)
#ENDIF ()


# set include path
include_directories(${SRC_DIR}
                    ${SRC_DIR}/uvpp/include
                    ${SRC_DIR}/uvpp/include/http
                    ${SRC_DIR}/format
                    ${SRC_DIR}/format/flv
                    ${SRC_DIR}/utils
                    ${SRC_DIR}/utils/av
                    ${SRC_DIR}/media
                    ${SRC_DIR}/net
                    ${SRC_DIR}/net/http
                    ${SRC_DIR}/net/rtmp
                    ${SRC_DIR}/net/tcp
                    ${SRC_DIR}/net/stun
                    ${SRC_DIR}/net/httpflv
                    ${SRC_DIR}/net/rtprtcp
                    ${SRC_DIR}/net/hls
                    ${SRC_DIR}/net/webrtc
                    ${SRC_DIR}/net/webrtc/libwebrtc
                    ${SRC_DIR}/transcode
                    ${SRC_DIR}/fileOp
                    ${SRC_DIR}/lib
                    ${SRC_DIR}/lib/xml
                    ${LIB3RD_DIR}/libuv/include
                    ${LIB3RD_DIR}/libsdptransform/include/sdptransform
                    ${LIB3RD_DIR}/libsrtp/include/srtp2
                    ${LIB3RD_DIR}/openssl/include/openssl
                    ${LIB3RD_DIR}/openssl/include
                    ${LIB3RD_DIR}/opus/include/opus
                    ${LIB3RD_DIR}/ffmpeg/include
                    ${LIB3RD_DIR}/bzip2/include
                    ${LIB3RD_DIR}/libmpeg/include
                    ${LIB3RD_DIR}/libflv/include
                    /usr/local/include
                    )
IF (WIN32)
include_directories(${SRC_DIR}/tmp_utils)
ENDIF ()

link_directories(/usr/local/lib64 /usr/local/lib)
link_directories(${LIB3RD_DIR}/libsdptransform/lib)
link_directories(${LIB3RD_DIR}/openssl/lib)
link_directories(${LIB3RD_DIR}/libsrtp/lib)
link_directories(${LIB3RD_DIR}/opus/lib)
link_directories(${LIB3RD_DIR}/ffmpeg/lib)
link_directories(${LIB3RD_DIR}/x264)
link_directories(${LIB3RD_DIR}/libuv/lib)
link_directories(${LIB3RD_DIR}/bzip2/lib)
link_directories(${LIB3RD_DIR}/fdk_aac)
link_directories(${LIB3RD_DIR}/zlib/lib)
link_directories(${LIB3RD_DIR}/libmpeg/lib)
link_directories(${LIB3RD_DIR}/libflv/lib)


################################################################

file(GLOB uvpp_src_files 
    "${SRC_DIR}/uvpp/*.cpp"
    "${SRC_DIR}/uvpp/http/*.cpp"
    )
add_library(uvpp STATIC
    ${uvpp_src_files})
    
target_include_directories(uvpp PRIVATE
    ${LIB3RD_DIR}/libuv/include
)

target_link_libraries(uvpp PRIVATE
    ssl
    crypto
)

target_compile_options(uvpp PRIVATE
    -Wall
    -Wno-deprecated
    -Wno-deprecated-declarations
    -Wno-reorder
    -fexceptions
    -frtti
    -fPIC
    -D__STDC_FORMAT_MACROS
)



file(GLOB MEDIA_SERVER_FILES
    "${SRC_DIR}/fileOp/*.cpp"
    "${SRC_DIR}/fileOp/*.c"
    "${SRC_DIR}/format/*.cpp"
    )

file(GLOB SIPPROXY_FILES
    ${SRC_DIR}/net/sip/SipProxy.cpp
    ${SRC_DIR}/net/sip/HTTPDigest.cpp
    ${SRC_DIR}/net/sip/MD5.cpp
    )

file(GLOB MEDIA_FILES
    "${SRC_DIR}/media/*.cpp"
    )

file(GLOB UTILS_FILES
    ${SRC_DIR}/utils/utils.cpp
    ${SRC_DIR}/utils/config.cpp
    ${SRC_DIR}/utils/DataBuffer.cpp
    ${SRC_DIR}/utils/ByteStream.cpp
    ${SRC_DIR}/utils/ByteCrypto.cpp
    ${SRC_DIR}/utils/av/GopCache.cpp
)

file(GLOB GB_FILES
    ${SRC_DIR}/net/gb/GbSrv.cpp
    ${SRC_DIR}/net/gb/GbCli.cpp
    ${SRC_DIR}/net/gb/GbMedia.cpp
)

file(GLOB RTPRTCP_FILES
    ${SRC_DIR}/net/rtprtcp/RtpPacket.cpp
    ${SRC_DIR}/net/rtprtcp/RtpSender.cpp
    ${SRC_DIR}/net/rtprtcp/RtpReceiver.cpp
)

file(GLOB RTMP_FILES
    ${SRC_DIR}/net/rtmp/RtmpSrv.cpp
    ${SRC_DIR}/net/rtmp/RtmpServerSession.cpp
    ${SRC_DIR}/net/rtmp/RtmpClientSession.cpp
    ${SRC_DIR}/net/rtmp/RtmpSessionBase.cpp
    ${SRC_DIR}/net/rtmp/RtmpCtlHandler.cpp
    ${SRC_DIR}/net/rtmp/RtmpHandshake.cpp
    ${SRC_DIR}/net/rtmp/ChunkStream.cpp
    ${SRC_DIR}/net/rtmp/RtmpWriter.cpp
    ${SRC_DIR}/net/rtmp/RtmpRelay.cpp
)

file(GLOB WEBRTC_FILES
    ${SRC_DIR}/net/webrtc/SdpAnalyze.cpp
    ${SRC_DIR}/net/webrtc/User.cpp
    ${SRC_DIR}/net/webrtc/LiveUserInfo.cpp
    ${SRC_DIR}/net/webrtc/RtcMediaInfo.cpp
    ${SRC_DIR}/net/webrtc/RtcBaseSession.cpp
    ${SRC_DIR}/net/webrtc/RtcSession.cpp
    ${SRC_DIR}/net/webrtc/RtcConsumer.cpp
    ${SRC_DIR}/net/webrtc/RtcSinkWriter.cpp
    ${SRC_DIR}/net/webrtc/RtcDtls.cpp
    ${SRC_DIR}/net/webrtc/SrtpSession.cpp
    ${SRC_DIR}/net/webrtc/SupportRtcInfo.cpp
    ${SRC_DIR}/net/webrtc/RtcProducer.cpp
    ${SRC_DIR}/net/webrtc/RtpRecvStream.cpp
    ${SRC_DIR}/net/webrtc/RtpSendStream.cpp
    ${SRC_DIR}/net/webrtc/NackGenerator.cpp
    ${SRC_DIR}/net/webrtc/PackHandleAudio.cpp
    ${SRC_DIR}/net/webrtc/jitterbuffer.cpp
    ${SRC_DIR}/net/webrtc/PackHandleH264.cpp
    ${SRC_DIR}/net/webrtc/PackHandleVp8.cpp
    ${SRC_DIR}/net/webrtc/RtpH264Pack.cpp
    ${SRC_DIR}/net/webrtc/RoomSrv.cpp
    ${SRC_DIR}/net/webrtc/WhipSignal.cpp
    ${SRC_DIR}/net/webrtc/SdpAnswerBuilder.cpp
    ${SRC_DIR}/net/webrtc/RoomState.cpp
    ${SRC_DIR}/net/webrtc/LiveBridge.cpp
    ${SRC_DIR}/net/webrtc/rtmp2rtc.cpp
    ${SRC_DIR}/net/webrtc/file2rtc.cpp
    ${SRC_DIR}/net/webrtc/libwebrtc/modules/remote_bitrate_estimator/bwe_defines.cc
    ${SRC_DIR}/net/webrtc/libwebrtc/modules/remote_bitrate_estimator/inter_arrival.cc
    ${SRC_DIR}/net/webrtc/libwebrtc/modules/remote_bitrate_estimator/overuse_detector.cc
    ${SRC_DIR}/net/webrtc/libwebrtc/modules/remote_bitrate_estimator/overuse_estimator.cc
    ${SRC_DIR}/net/webrtc/libwebrtc/modules/remote_bitrate_estimator/remote_bitrate_estimator_abs_send_time.cc
)

file(GLOB HLS_FILES
    ${SRC_DIR}/format/mpegts/MpegtsMux.cpp
    ${SRC_DIR}/net/hls/HlsWorker.cpp
    ${SRC_DIR}/net/hls/HlsWriter.cpp
    ${SRC_DIR}/net/hls/MpegtsHandle.cpp
)

file(GLOB HTTP_FLV_FILE
    ${SRC_DIR}/net/httpflv/HttpflvSrv.cpp
    ${SRC_DIR}/net/httpflv/HttpflvWriter.cpp
)

file(GLOB WS_FLV_FILE
    ${SRC_DIR}/net/websocket/WsSrv.cpp
    ${SRC_DIR}/net/websocket/WsSession.cpp
    ${SRC_DIR}/net/websocket/WsSessionBase.cpp
    ${SRC_DIR}/net/websocket/WsFrame.cpp
    ${SRC_DIR}/net/websocket/WsFlvWriter.cpp
)

file(GLOB FLV_FILE
    ${SRC_DIR}/format/flv/FlvDemux.cpp
    ${SRC_DIR}/format/flv/flv_mux.cpp
    ${SRC_DIR}/format/flv/FlvPub.cpp
)

file(GLOB MPEG_FILE
    ${SRC_DIR}/format/mpegts/PsDemux.cpp
    ${SRC_DIR}/format/mpegts/PsMux.cpp
    ${SRC_DIR}/format/mpegts/TsDemux.cpp
    ${SRC_DIR}/format/mpegts/TsMux.cpp
)

file(GLOB APP_LIB_FILE
    ${SRC_DIR}/lib/xml/tinyxml2.cpp
)

file(GLOB TRANSCODE_FILE
    ${SRC_DIR}/transcode/decode.cpp
    ${SRC_DIR}/transcode/encode.cpp
    ${SRC_DIR}/transcode/filter.cpp
    ${SRC_DIR}/transcode/transcode.cpp
)


add_executable(app
            main.cpp
            ${MEDIA_FILES}
            ${UTILS_FILES}
            ${RTPRTCP_FILES}
            ${RTMP_FILES}
            ${WEBRTC_FILES}
            ${MPEG_FILE}
            # ${HLS_FILES}
            ${APP_LIB_FILE}
            ${HTTP_FLV_FILE}
            ${FLV_FILE}
            ${TRANSCODE_FILE}
            ${SRC_DIR}/net/http/HttpSession.cpp
            ${SRC_DIR}/net/http/HttpSrv.cpp
            ${SRC_DIR}/net/stun/StunPkt.cpp
            ${SRC_DIR}/net/httpapi/HttpApiSrv.cpp
            ${WS_FLV_FILE}
            ${MEDIA_SERVER_FILES}
            )

if(X_SUP_GB)
    target_sources(app PRIVATE
        ${SIPPROXY_FILES}
        ${GB_FILES}
    )
endif()

target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${SRC_DIR}/fileOp
    ${SRC_DIR}/format
    ${SRC_DIR}/format/flv
    ${SRC_DIR}/format/mpegts
    ${SRC_DIR}/utils
    ${SRC_DIR}/utils/av
    ${SRC_DIR}/media
    ${SRC_DIR}/net
    ${SRC_DIR}/net/http
    ${SRC_DIR}/net/rtmp
    ${SRC_DIR}/net/tcp
    ${SRC_DIR}/net/stun
    ${SRC_DIR}/net/httpflv
    ${SRC_DIR}/net/rtprtcp
    ${SRC_DIR}/net/hls
    ${SRC_DIR}/net/webrtc
    ${SRC_DIR}/net/webrtc/libwebrtc
    ${SRC_DIR}/transcode
    ${SRC_DIR}/lib
    ${SRC_DIR}/lib/xml
    ${LIB3RD_DIR}/libsdptransform/include/sdptransform
    ${LIB3RD_DIR}/libsrtp/include/srtp2
    ${LIB3RD_DIR}/openssl/include/openssl
    ${LIB3RD_DIR}/openssl/include
    ${LIB3RD_DIR}/opus/include/opus
    ${LIB3RD_DIR}/ffmpeg/include
    ${LIB3RD_DIR}/bzip2/include
    ${LIB3RD_DIR}/libmpeg/include
    ${LIB3RD_DIR}/libflv/include
    /usr/local/include
)

IF (WIN32)
target_include_directories(app PRIVATE
    ${SRC_DIR}/tmp_utils
)
ENDIF ()

target_link_libraries(app PRIVATE
    avfilter
    avformat
    avcodec
    avutil
    swscale
    swresample
    x264
    fdk-aac
    opus
    ssl
    crypto
    srtp2
    sdptransform
    z
    m
    bz2
    uvpp
    uv
    mpeg
    flv
)

IF (UNIX)
target_link_libraries(app PRIVATE
    pthread
    rt
    dl
)
ELSEIF (WIN32)
target_link_libraries(app PRIVATE
    ws2_32
    Dbghelp
    Userenv
    Iphlpapi
    bCrypt
    secur32
    crypt32
)
ENDIF ()
