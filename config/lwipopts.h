/*
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef __LWIPOPTS_H__
#define __LWIPOPTS_H__

/**
 * NO_SYS==0: Use RTOS
 */
#define NO_SYS 0

/**
 * SYS_LIGHTWEIGHT_PROT==1: Use lightweight protection
 */
#define SYS_LIGHTWEIGHT_PROT 1

/*
 * ------------------------------------
 * ---------- Memory options ----------
 * ------------------------------------
 */
#define MEM_ALIGNMENT 4

#ifdef CONFIG_NETWORK_HIGH_PERF
#define MEM_SIZE (40 * 1024)
#else
#define MEM_SIZE (20 * 1024)
#endif

/*
 * -----------------------------------------------
 * ---------- Internal Memory Pool Sizes ----------
 * -----------------------------------------------
 */
#define MEMP_NUM_PBUF           20
#define MEMP_NUM_TCP_PCB        8
#define MEMP_NUM_TCP_PCB_LISTEN 4
#define MEMP_NUM_TCP_SEG        16
#define MEMP_NUM_NETBUF         16
#define MEMP_NUM_NETCONN        16
#define MEMP_NUM_UDP_PCB        8
#define MEMP_NUM_SYS_TIMEOUT    20

/*
 * ------------------------------------
 * ---------- Pbuf options ----------
 * ------------------------------------
 */
#define PBUF_POOL_SIZE       32
#define PBUF_POOL_BUFSIZE    1580

/*
 * ---------------------------------
 * ---------- TCP options ----------
 * ---------------------------------
 */
#define LWIP_TCP                1
#define TCP_MSS                 1460
#define TCP_SND_BUF             (4 * TCP_MSS)
#define TCP_WND                 (4 * TCP_MSS)
#define LWIP_TCP_KEEPALIVE      1
#define TCP_LISTEN_BACKLOG      1

/*
 * ---------------------------------
 * ---------- UDP options ----------
 * ---------------------------------
 */
#define LWIP_UDP 1

/*
 * ---------------------------------
 * ---------- RAW options ----------
 * ---------------------------------
 */
#define LWIP_RAW 1

/*
 * ------------------------------------
 * ---------- DHCP options ----------
 * ------------------------------------
 */
#define LWIP_DHCP 1

/*
 * ------------------------------------
 * ---------- DNS options ----------
 * ------------------------------------
 */
#define LWIP_DNS            1
#define DNS_TABLE_SIZE      2
#define DNS_MAX_NAME_LENGTH 64
#define DNS_MAX_SERVERS     2

/*
 * ------------------------------------
 * ---------- IGMP options ----------
 * ------------------------------------
 */
#define LWIP_IGMP 1

/*
 * ---------------------------------------
 * ---------- IPv4/IPv6 options ----------
 * ---------------------------------------
 */
#define LWIP_IPV4 1
#define LWIP_IPV6 0

/*
 * ------------------------------------
 * ---------- Socket options ----------
 * ------------------------------------
 */
#define LWIP_SOCKET         1
#define LWIP_NETCONN        1
#define LWIP_NETIF_API      1
#define LWIP_COMPAT_SOCKETS 2

#define SO_REUSE         1
#define SO_REUSE_RXTOALL 1

#define LWIP_SO_SNDTIMEO 1
#define LWIP_SO_RCVTIMEO 1

/*
 * ------------------------------------
 * ---------- Thread options ----------
 * ------------------------------------
 */
#define TCPIP_THREAD_NAME      "tcp/ip"
#define TCPIP_THREAD_STACKSIZE 1024
#define TCPIP_THREAD_PRIO      (configMAX_PRIORITIES - 3)
#define TCPIP_MBOX_SIZE        32

#define DEFAULT_THREAD_STACKSIZE 512
#define DEFAULT_THREAD_PRIO      1

#define DEFAULT_RAW_RECVMBOX_SIZE  12
#define DEFAULT_UDP_RECVMBOX_SIZE  12
#define DEFAULT_TCP_RECVMBOX_SIZE  12
#define DEFAULT_ACCEPTMBOX_SIZE    12

/*
 * ------------------------------------
 * ---------- Debug options ----------
 * ------------------------------------
 */
#define LWIP_DEBUG       1
#define LWIP_DEBUG_TRACE 1

/*
 * =====================================
 * ========== PPP OPTIONS ==========
 * =====================================
 */
#define PPP_SUPPORT                     1
#define PPPOS_SUPPORT                   1

/* PPP IPv4 support */
#define PPP_IPV4_SUPPORT                1

/* PPP IPv6 support */
#define PPP_IPV6_SUPPORT                0

/* Authentication support */
#define PAP_SUPPORT                     1
#define CHAP_SUPPORT                    1
#define MSCHAP_SUPPORT                  0
#define EAP_SUPPORT                     0

/* PPP memory pool */
#define MEMP_NUM_PPP_PCB                1
#define MEMP_NUM_PPPOS_INTERFACES       1

/* PPP debug - disabled to reduce log output */
#define PPP_DEBUG                       LWIP_DBG_OFF

/* PPP phase notification */
#define PPP_NOTIFY_PHASE                1

/* VJ compression */
#define VJ_SUPPORT                      0  /* Disabled - Quectel modems reject VJ compression */

/* CCP/MPPE (optional, for encryption) */
#define CCP_SUPPORT                     0
#define MPPE_SUPPORT                    0

/* PPP timeout values */
#define PPP_DEF_TIMEOUT                 1000    /* Default timeout in milliseconds */
#define PPP_MAX_TIMEOUT                 30000   /* Maximum timeout in milliseconds */

/*
 * ----------------------------------------
 * ---------- Statistics options ----------
 * ----------------------------------------
 */
#define LWIP_STATS         1
#define LWIP_STATS_DISPLAY 1

/*
 * ----------------------------------------
 * ---------- Random number options ----------
 * ----------------------------------------
 */
#define LWIP_DEFINE_LWIP_RAND_IN_CC_H 1

/*
 * ----------------------------------------
 * ---------- Hook options ----------
 * ----------------------------------------
 */
#define LWIP_NUM_NETIF_CLIENT_DATA 10

#define LWIP_TCPIP_CORE_LOCKING     1
#define LWIP_NETCONN_SEM_PER_THREAD 0
#define LWIP_NETCONN_FULLDUPLEX     0

#define LWIP_PROVIDE_ERRNO 1
#define ERRNO              1

#endif /* __LWIPOPTS_H__ */
