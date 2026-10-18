

#ifndef app_dvr_file_H
#define app_dvr_file_H

#include <string>
static const std::string dvrf_gb_srv_recv_264 = "gb_srv_recv.h264";

// clang-format off
// ------------------------------------
#define DVRF_gb_send_ps             DVR_MAKE_FILE_NAME("gb_send.ps")
#define DVRF_gb_send_rtp            DVR_MAKE_FILE_NAME("gb_send.rtp")
#define DVRF_gb_send_udp_rtp        DVR_MAKE_FILE_NAME("gb_send_udp.rtp")
#define DVRF_gb_send_tcp_rtp        DVR_MAKE_FILE_NAME("gb_send_tcp.rtp")
// #define DVRF_gb_send_tcp_rtp_bin    DVR_MAKE_FILE_NAME("gb_send_tcp_rtp.bin")

#define DVRF_gb_recv_rtp            DVR_MAKE_FILE_NAME("gb_recv.rtp")
#define DVRF_gb_recv_udp_rtp        DVR_MAKE_FILE_NAME("gb_recv_udp.rtp")
#define DVRF_gb_recv_tcp_rtp        DVR_MAKE_FILE_NAME("gb_recv_tcp.rtp")
#define DVRF_gb_recv_tcp_rtp_bin    DVR_MAKE_FILE_NAME("gb_recv_tcp_rtp.bin")
#define DVRF_GB_SRV_RECV_RTP_PY     DVR_MAKE_FILE_NAME("gb_srv_recv_rtp.ps")


// ------------------------------------
#define DVRF_D_rtmp_handle_audio_opus_origin_XXX_rtp(xxx)   DVR_MAKE_FILE_NAME("rtmp_handle_audio_opus_origin_"+xxx + ".rtp")
#define DVRF_D_rtmp_handle_XXX_aac(xxx)                     DVR_MAKE_FILE_NAME("rtmp_handle_"+xxx + ".aac")
#define DVRF_D_rtmp_handle_XXX_opus(xxx)                    DVR_MAKE_FILE_NAME("rtmp_handle_"+xxx + ".opus")

// clang-format on

#endif
