
#ifndef _APP_KERNEL_H
#define _APP_KERNEL_H

#define _D_USE_NEW_RTP_ 1
#define _D_USE_RTP_RECV_ 1

#define _X_SUP_RTMP_ 1


// --------------------------------------

#ifdef WIN32

#include <cstdint>
#include <cstring>
#include <winsock2.h>
#include <Ws2tcpip.h>  
#include <windows.h>

#define _x_htonl htonl
#define _x_htons htons
#define _x_ntohl ntohl
#define _x_ntohs ntohs

#define bzero(p, s) memset((p), 0, (s))
#define usleep(x) (Sleep)((x) / 1000)

#endif


// --------------------------------------

#ifdef __linux__

#define _x_htonl htonl
#define _x_htons htons
#define _x_ntohl ntohl
#define _x_ntohs ntohs

#endif

#endif

