/**
 * @file network_tests.c
 *
 * @brief Network connectivity and performance tests implementation
 *
 * Copyright 2025 Quectel
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "network_tests.h"
#include "log_manager.h"
#include "fsl_debug_console.h"
#include "ql_os.h"
#include "ql_mem.h"
#include "ql_utils.h"
#include "lwip/netif.h"
#include "lwip/ip_addr.h"
#include "lwip/dns.h"
#include "lwip/inet.h"
#include "lwip/icmp.h"
#include "lwip/prot/icmp.h"
#include "lwip/inet_chksum.h"
#include "lwip/sockets.h"
#include "lwip/raw.h"
#include <string.h>

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#define PING_TEST_PAYLOAD_SIZE  32
#define DNS_TEST_TIMEOUT_MS    15000
#define SPEED_TEST_DURATION_MS  10000

/* TCP/UDP speed test server configuration */
/* Note: These servers may not always be available. Replace with your own iperf3 server if needed. */
#define SPEED_TEST_SERVER_HOST  "iperf.he.net" //"65.19.167.36"  /* iperf.he.net */
#define SPEED_TEST_TCP_PORT     5201
#define SPEED_TEST_UDP_PORT     5201

/*******************************************************************************
 * Local Variables
 ******************************************************************************/

static int g_ping_recv_count = 0;
static int g_ping_round_trip_times[4] = {0};
static uint32_t g_ping_send_times[4] = {0};

/* DNS resolution state */
static volatile int g_dns_done = 0;
static ip_addr_t g_dns_result;

/*******************************************************************************
 * Local Functions
 ******************************************************************************/

/*!
 * @brief DNS resolution callback function
 */
static void dns_callback(const char *name, const ip_addr_t *ipaddr, void *callback_arg)
{
    (void)callback_arg;
    
    if (ipaddr != NULL)
    {
        PRINTF("[DNS] %s resolved to %s\r\n", name, ipaddr_ntoa(ipaddr));
        g_dns_result = *ipaddr;
        g_dns_done = 1;
    }
    else
    {
        PRINTF("[DNS] Failed to resolve %s\r\n", name);
        g_dns_done = 2;  /* Mark as error */
    }
}

/*!
 * @brief Ping receive callback for raw PCB
 */
static u8_t ping_recv_callback(void *arg, struct raw_pcb *pcb, struct pbuf *p, const ip_addr_t *addr)
{
    struct icmp_echo_hdr *iecho;
    int i;
    
    if ((p->tot_len >= (IP_HLEN + sizeof(struct icmp_echo_hdr))) &&
        pbuf_remove_header(p, IP_HLEN) == 0)
    {
        iecho = (struct icmp_echo_hdr *)p->payload;
        
        /* Check if it's an echo reply with matching ID */
        if ((iecho->type == ICMP_ER) && (iecho->id == lwip_htons(0x1234)))
        {
            uint16_t seqno = lwip_ntohs(iecho->seqno);
            
            /* Find matching ping request */
            for (i = 0; i < 4; i++)
            {
                if (seqno == (i + 1) && g_ping_send_times[i] > 0 && g_ping_round_trip_times[i] == 0)
                {
                    uint32_t rtt = ql_os_uptime_ms() - g_ping_send_times[i];
                    g_ping_round_trip_times[i] = rtt;
                    g_ping_recv_count++;
                    
                    PRINTF("[Ping] Reply from %s: icmp_seq=%d time=%lums\r\n",
                           ip4addr_ntoa(addr), seqno, rtt);
                    break;
                }
            }
            
            pbuf_free(p);
            return 1; /* eat the packet */
        }
        
        /* not eaten, restore original packet */
        pbuf_add_header_force(p, IP_HLEN);
    }
    
    return 0; /* don't eat the packet */
}

/*******************************************************************************
 * Public Functions
 ******************************************************************************/

void Network_Test_DNS(const char *hostname)
{
    PRINTF("\r\n========================================\r\n");
    PRINTF("[DNS] Testing DNS resolution for %s\r\n", hostname);
    PRINTF("========================================\r\n");
    
    /* Print DNS server status */
    const ip_addr_t *dns1 = dns_getserver(0);
    const ip_addr_t *dns2 = dns_getserver(1);
    PRINTF("[DNS] DNS1: %s\r\n", ipaddr_ntoa(dns1));
    PRINTF("[DNS] DNS2: %s\r\n", ipaddr_ntoa(dns2));
    
    /* Check if DNS servers are configured */
    if (ip4_addr_isany_val(*dns1))
    {
        PRINTF("[DNS] WARNING: No DNS servers configured!\r\n");
        PRINTF("[DNS] Setting fallback DNS server...\r\n");
        ip_addr_t fallback_dns;
        ip4addr_aton("8.8.8.8", &fallback_dns);
        dns_setserver(0, &fallback_dns);
        PRINTF("[DNS] Set fallback DNS1: 8.8.8.8\r\n");
    }
    
    /* Reset DNS state */
    g_dns_done = 0;
    ip_addr_t result_ip;
    
    PRINTF("[DNS] Starting DNS query...\r\n");
    err_t err = dns_gethostbyname(hostname, &result_ip, dns_callback, NULL);
    
    if (err == ERR_OK)
    {
        PRINTF("[DNS] DNS lookup completed synchronously\r\n");
        PRINTF("[DNS] Result: %s\r\n", ipaddr_ntoa(&result_ip));
    }
    else if (err == ERR_INPROGRESS)
    {
        PRINTF("[DNS] DNS lookup in progress (async), waiting for callback...\r\n");
        PRINTF("[DNS] Timeout: %dms\r\n", DNS_TEST_TIMEOUT_MS);
        
        /* Wait for callback with timeout */
        uint32_t start_time = ql_os_uptime_ms();
        while (g_dns_done == 0)
        {
            ql_os_task_sleep_ms(100);
            
            /* Check timeout */
            if (ql_os_uptime_ms() - start_time > DNS_TEST_TIMEOUT_MS)
            {
                PRINTF("[DNS] DNS query timeout!\r\n");
                g_dns_done = 3;  /* Timeout */
                break;
            }
        }
        
        /* Check result */
        if (g_dns_done == 1)
        {
            PRINTF("[DNS] DNS query successful: %s\r\n", ipaddr_ntoa(&g_dns_result));
        }
        else if (g_dns_done == 2)
        {
            PRINTF("[DNS] DNS query failed (callback reported error)\r\n");
        }
        else if (g_dns_done == 3)
        {
            PRINTF("[DNS] DNS query failed (timeout)\r\n");
        }
    }
    else
    {
        PRINTF("[DNS] DNS lookup failed immediately: %d\r\n", err);
    }
    
    PRINTF("========================================\r\n");
}

void Network_Test_Ping(const char *host)
{
    PRINTF("\r\n========================================\r\n");
    PRINTF("[Ping] Testing connectivity to %s\r\n", host);
    PRINTF("========================================\r\n");
    
    ip_addr_t targetIP;
    struct raw_pcb *ping_pcb;
    struct pbuf *p;
    struct icmp_echo_hdr *iecho;
    int i;
    int sent_count = 0;
    int recv_count = 0;
    int valid_rtt = 0;
    uint32_t ping_size = sizeof(struct icmp_echo_hdr) + PING_TEST_PAYLOAD_SIZE;
    
    /* Reset statistics */
    g_ping_recv_count = 0;
    memset(g_ping_round_trip_times, 0, sizeof(g_ping_round_trip_times));
    memset(g_ping_send_times, 0, sizeof(g_ping_send_times));
    
    /* First resolve hostname if needed */
    if (ip4addr_aton(host, &targetIP) == 0)
    {
        PRINTF("[Ping] Resolving %s...\r\n", host);
        
        /* Reset DNS state */
        g_dns_done = 0;
        
        err_t err = dns_gethostbyname(host, &targetIP, dns_callback, NULL);
        
        if (err == ERR_OK)
        {
            PRINTF("[Ping] Resolved synchronously: %s\r\n", ip4addr_ntoa(&targetIP));
        }
        else if (err == ERR_INPROGRESS)
        {
            PRINTF("[Ping] Waiting for DNS resolution...\r\n");
            
            /* Wait for callback with timeout */
            uint32_t start_time = ql_os_uptime_ms();
            while (g_dns_done == 0)
            {
                ql_os_task_sleep_ms(100);
                
                /* Check timeout */
                if (ql_os_uptime_ms() - start_time > 10000)
                {
                    PRINTF("[Ping] DNS resolution timeout!\r\n");
                    return;
                }
            }
            
            /* Check result */
            if (g_dns_done == 1)
            {
                targetIP = g_dns_result;
                PRINTF("[Ping] Resolved: %s\r\n", ip4addr_ntoa(&targetIP));
            }
            else
            {
                PRINTF("[Ping] DNS resolution failed\r\n");
                return;
            }
        }
        else
        {
            PRINTF("[Ping] DNS resolution failed: %d\r\n", err);
            return;
        }
    }
    
    PRINTF("[Ping] Target IP: %s\r\n", ip4addr_ntoa(&targetIP));
    PRINTF("[Ping] Payload size: %d bytes\r\n", PING_TEST_PAYLOAD_SIZE);
    
    /* Create raw PCB for ICMP */
    ping_pcb = raw_new(IP_PROTO_ICMP);
    if (ping_pcb == NULL)
    {
        PRINTF("[Ping] Failed to create raw PCB\r\n");
        return;
    }
    
    /* Set up receive callback */
    raw_recv(ping_pcb, ping_recv_callback, NULL);
    raw_bind(ping_pcb, IP_ADDR_ANY);
    
    /* Send 4 ping packets */
    for (i = 0; i < 4; i++)
    {
        /* Allocate pbuf for ping packet */
        p = pbuf_alloc(PBUF_IP, (u16_t)ping_size, PBUF_RAM);
        if (p == NULL)
        {
            PRINTF("[Ping] Failed to allocate pbuf\r\n");
            break;
        }
        
        if ((p->len == p->tot_len) && (p->next == NULL))
        {
            iecho = (struct icmp_echo_hdr *)p->payload;
            
            /* Build ICMP echo request */
            ICMPH_TYPE_SET(iecho, ICMP_ECHO);
            ICMPH_CODE_SET(iecho, 0);
            iecho->id = lwip_htons(0x1234);
            iecho->seqno = lwip_htons(i + 1);
            
            /* Fill data with pattern */
            memset((u8_t *)iecho + sizeof(struct icmp_echo_hdr), 'A' + i, PING_TEST_PAYLOAD_SIZE);
            
            /* Calculate checksum */
            iecho->chksum = 0;
            iecho->chksum = inet_chksum(iecho, (u16_t)ping_size);
            
            /* Send ping request */
            err_t err = raw_sendto(ping_pcb, p, &targetIP);
            if (err == ERR_OK)
            {
                g_ping_send_times[i] = ql_os_uptime_ms();
                sent_count++;
            }
            else
            {
                PRINTF("[Ping] Send failed: %d\r\n", err);
            }
        }
        
        pbuf_free(p);
        
        /* Wait for reply */
        ql_os_task_sleep_ms(1000);
    }
    
    /* Clean up */
    raw_remove(ping_pcb);
    
    /* Print statistics */
    recv_count = g_ping_recv_count;
    
    PRINTF("\r\n--- %s ping statistics ---\r\n", host);
    PRINTF("%d packets transmitted, %d received, %d%% packet loss\r\n",
           sent_count, recv_count, sent_count > 0 ? (sent_count - recv_count) * 100 / sent_count : 0);
    
    if (recv_count > 0)
    {
        int min_rtt = g_ping_round_trip_times[0];
        int max_rtt = g_ping_round_trip_times[0];
        int total_rtt = 0;
        for (i = 0; i < 4; i++)
        {
            if (g_ping_round_trip_times[i] > 0)
            {
                if (g_ping_round_trip_times[i] < min_rtt) min_rtt = g_ping_round_trip_times[i];
                if (g_ping_round_trip_times[i] > max_rtt) max_rtt = g_ping_round_trip_times[i];
                total_rtt += g_ping_round_trip_times[i];
                valid_rtt++;
            }
        }
        PRINTF("rtt min/avg/max = %d/%d/%d ms\r\n",
               min_rtt, total_rtt / valid_rtt, max_rtt);
    }
    
    PRINTF("========================================\r\n");
}

void Network_Test_TCP_Download(const char *host, uint16_t port)
{
    PRINTF("\r\n========================================\r\n");
    PRINTF("[TCP-DL] Testing download speed from %s:%d\r\n", host, port);
    PRINTF("========================================\r\n");
    
    int sockfd;
    struct sockaddr_in server_addr;
    char *buffer;
    uint32_t total_bytes = 0;
    uint32_t start_time, end_time;
    int ret;
    
    /* Allocate receive buffer */
    buffer = (char *)ql_malloc(4096);
    if (buffer == NULL)
    {
        PRINTF("[TCP-DL] Failed to allocate buffer\r\n");
        return;
    }
    
    /* Create TCP socket */
    sockfd = lwip_socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        PRINTF("[TCP-DL] Failed to create socket\r\n");
        ql_free(buffer);
        return;
    }
    
    /* Set up server address */
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = lwip_htons(port);
    
    /* Resolve host or use directly */
    if (ip4addr_aton(host, (ip4_addr_t *)&server_addr.sin_addr) == 0)
    {
        PRINTF("[TCP-DL] Resolving %s...\r\n", host);
        
        /* Reset DNS state */
        g_dns_done = 0;
        ip_addr_t ip;
        
        err_t err = dns_gethostbyname(host, &ip, dns_callback, NULL);
        
        if (err == ERR_OK)
        {
            PRINTF("[TCP-DL] Resolved: %s\r\n", ipaddr_ntoa(&ip));
            server_addr.sin_addr.s_addr = ip.addr;
        }
        else if (err == ERR_INPROGRESS)
        {
            PRINTF("[TCP-DL] Waiting for DNS resolution...\r\n");
            
            /* Wait for callback with timeout */
            uint32_t start_time = ql_os_uptime_ms();
            while (g_dns_done == 0)
            {
                ql_os_task_sleep_ms(100);
                
                /* Check timeout */
                if (ql_os_uptime_ms() - start_time > 10000)
                {
                    PRINTF("[TCP-DL] DNS resolution timeout!\r\n");
                    lwip_close(sockfd);
                    ql_free(buffer);
                    return;
                }
            }
            
            /* Check result */
            if (g_dns_done == 1)
            {
                server_addr.sin_addr.s_addr = g_dns_result.addr;
                PRINTF("[TCP-DL] Resolved: %s\r\n", ipaddr_ntoa(&g_dns_result));
            }
            else
            {
                PRINTF("[TCP-DL] DNS resolution failed\r\n");
                lwip_close(sockfd);
                ql_free(buffer);
                return;
            }
        }
        else
        {
            PRINTF("[TCP-DL] DNS resolution failed: %d\r\n", err);
            lwip_close(sockfd);
            ql_free(buffer);
            return;
        }
    }
    
    PRINTF("[TCP-DL] Connecting to %s:%d...\r\n", 
           inet_ntoa(server_addr.sin_addr), port);
    
    /* Connect to server */
    ret = lwip_connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr));
    if (ret < 0)
    {
        PRINTF("[TCP-DL] Connect failed: %d\r\n", ret);
        lwip_close(sockfd);
        ql_free(buffer);
        return;
    }
    
    PRINTF("[TCP-DL] Connected! Starting download test...\r\n");
    PRINTF("[TCP-DL] Receiving data for %d seconds...\r\n", SPEED_TEST_DURATION_MS / 1000);
    
    /* Set receive timeout */
    struct timeval tv;
    tv.tv_sec = SPEED_TEST_DURATION_MS / 1000;
    tv.tv_usec = 0;
    lwip_setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    
    start_time = ql_os_uptime_ms();
    
    /* Receive data */
    while (1)
    {
        end_time = ql_os_uptime_ms();
        if (end_time - start_time >= SPEED_TEST_DURATION_MS)
        {
            break;
        }
        
        ret = lwip_recv(sockfd, buffer, 4096, 0);
        if (ret <= 0)
        {
            break;
        }
        total_bytes += ret;
    }
    
    end_time = ql_os_uptime_ms();
    
    lwip_close(sockfd);
    ql_free(buffer);
    
    uint32_t duration_sec = (end_time - start_time) / 1000;
    if (duration_sec == 0) duration_sec = 1;
    
    double speed_bps = (double)total_bytes * 8 / duration_sec;
    double speed_kbps = speed_bps / 1024;
    double speed_mbps = speed_kbps / 1024;
    
    PRINTF("\r\n--- TCP Download Statistics ---\r\n");
    PRINTF("Bytes received: %lu\r\n", total_bytes);
    PRINTF("Duration: %lu seconds\r\n", duration_sec);
    PRINTF("Speed: %.2f Mbps (%.2f KB/s)\r\n", speed_mbps, speed_kbps);
    PRINTF("========================================\r\n");
}

void Network_Test_UDP_Upload(const char *host, uint16_t port)
{
    PRINTF("\r\n========================================\r\n");
    PRINTF("[UDP-UL] Testing upload speed to %s:%d\r\n", host, port);
    PRINTF("========================================\r\n");
    
    int sockfd;
    struct sockaddr_in server_addr;
    char *buffer;
    uint32_t total_bytes = 0;
    uint32_t start_time, end_time;
    int ret;
    
    /* Allocate send buffer */
    buffer = (char *)ql_malloc(1024);
    if (buffer == NULL)
    {
        PRINTF("[UDP-UL] Failed to allocate buffer\r\n");
        return;
    }
    
    /* Fill buffer with pattern */
    memset(buffer, 'A', 1024);
    
    /* Create UDP socket */
    sockfd = lwip_socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0)
    {
        PRINTF("[UDP-UL] Failed to create socket\r\n");
        ql_free(buffer);
        return;
    }
    
    /* Set up server address */
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = lwip_htons(port);
    
    /* Resolve host or use directly */
    if (ip4addr_aton(host, (ip4_addr_t *)&server_addr.sin_addr) == 0)
    {
        PRINTF("[UDP-UL] Resolving %s...\r\n", host);
        
        /* Reset DNS state */
        g_dns_done = 0;
        ip_addr_t ip;
        
        err_t err = dns_gethostbyname(host, &ip, dns_callback, NULL);
        
        if (err == ERR_OK)
        {
            PRINTF("[UDP-UL] Resolved: %s\r\n", ipaddr_ntoa(&ip));
            server_addr.sin_addr.s_addr = ip.addr;
        }
        else if (err == ERR_INPROGRESS)
        {
            PRINTF("[UDP-UL] Waiting for DNS resolution...\r\n");
            
            /* Wait for callback with timeout */
            uint32_t start_time = ql_os_uptime_ms();
            while (g_dns_done == 0)
            {
                ql_os_task_sleep_ms(100);
                
                /* Check timeout */
                if (ql_os_uptime_ms() - start_time > 10000)
                {
                    PRINTF("[UDP-UL] DNS resolution timeout!\r\n");
                    lwip_close(sockfd);
                    ql_free(buffer);
                    return;
                }
            }
            
            /* Check result */
            if (g_dns_done == 1)
            {
                server_addr.sin_addr.s_addr = g_dns_result.addr;
                PRINTF("[UDP-UL] Resolved: %s\r\n", ipaddr_ntoa(&g_dns_result));
            }
            else
            {
                PRINTF("[UDP-UL] DNS resolution failed\r\n");
                lwip_close(sockfd);
                ql_free(buffer);
                return;
            }
        }
        else
        {
            PRINTF("[UDP-UL] DNS resolution failed: %d\r\n", err);
            lwip_close(sockfd);
            ql_free(buffer);
            return;
        }
    }
    
    PRINTF("[UDP-UL] Target: %s:%d\r\n", 
           inet_ntoa(server_addr.sin_addr), port);
    PRINTF("[UDP-UL] Sending data for %d seconds...\r\n", SPEED_TEST_DURATION_MS / 1000);
    
    /* Set send timeout */
    struct timeval tv;
    tv.tv_sec = SPEED_TEST_DURATION_MS / 1000;
    tv.tv_usec = 0;
    lwip_setsockopt(sockfd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    
    start_time = ql_os_uptime_ms();
    
    /* Send data */
    while (1)
    {
        end_time = ql_os_uptime_ms();
        if (end_time - start_time >= SPEED_TEST_DURATION_MS)
        {
            break;
        }
        
        ret = lwip_sendto(sockfd, buffer, 1024, 0,
                         (struct sockaddr *)&server_addr, sizeof(server_addr));
        if (ret <= 0)
        {
            PRINTF("[UDP-UL] Send failed: %d\r\n", ret);
            break;
        }
        total_bytes += ret;
    }
    
    end_time = ql_os_uptime_ms();
    
    lwip_close(sockfd);
    ql_free(buffer);
    
    uint32_t duration_sec = (end_time - start_time) / 1000;
    if (duration_sec == 0) duration_sec = 1;
    
    double speed_bps = (double)total_bytes * 8 / duration_sec;
    double speed_kbps = speed_bps / 1024;
    double speed_mbps = speed_kbps / 1024;
    
    PRINTF("\r\n--- UDP Upload Statistics ---\r\n");
    PRINTF("Bytes sent: %lu\r\n", total_bytes);
    PRINTF("Duration: %lu seconds\r\n", duration_sec);
    PRINTF("Speed: %.2f Mbps (%.2f KB/s)\r\n", speed_mbps, speed_kbps);
    PRINTF("========================================\r\n");
}

void Network_Test_RunAll(void)
{
    PRINTF("\r\n========================================\r\n");
    PRINTF("[Test] Starting comprehensive network tests\r\n");
    PRINTF("========================================\r\n");

    /* Test log manager first */
    //PRINTF("\r\n[Test] Running log manager test first...\r\n");
    //Network_Test_LogManager();

    /* Wait for network to stabilize */
    ql_os_task_sleep_ms(2000);
    
    /* Test 1: DNS resolution */
    PRINTF("\r\n[Test] Test 1/4: DNS Resolution\r\n");
    Network_Test_DNS("www.baidu.com");
    ql_os_task_sleep_ms(1000);
    
    /* Test 2: Ping connectivity */
    PRINTF("\r\n[Test] Test 2/4: Ping Connectivity\r\n");
    Network_Test_Ping("8.8.8.8");
    ql_os_task_sleep_ms(1000);
    
    /* Test 3: Ping with hostname */
    PRINTF("\r\n[Test] Test 3/4: Ping with hostname\r\n");
    Network_Test_Ping("www.baidu.com");
    ql_os_task_sleep_ms(1000);
    
    /* Test 4: TCP download speed */
    PRINTF("\r\n[Test] Test 4/4: TCP Download Speed\r\n");
    PRINTF("[Test] Note: This requires an iperf3 server or compatible service\r\n");
    PRINTF("[Test] Server: %s:%d\r\n", SPEED_TEST_SERVER_HOST, SPEED_TEST_TCP_PORT);
    Network_Test_TCP_Download(SPEED_TEST_SERVER_HOST, SPEED_TEST_TCP_PORT);
    ql_os_task_sleep_ms(1000);
    
    /* Test 5: UDP upload speed */
    PRINTF("\r\n[Test] Test 5/5: UDP Upload Speed\r\n");
    PRINTF("[Test] Note: This requires an iperf3 server or compatible service\r\n");
    PRINTF("[Test] Server: %s:%d\r\n", SPEED_TEST_SERVER_HOST, SPEED_TEST_UDP_PORT);
    Network_Test_UDP_Upload(SPEED_TEST_SERVER_HOST, SPEED_TEST_UDP_PORT);
    
    PRINTF("\r\n========================================\r\n");
    PRINTF("[Test] All network tests completed\r\n");
    PRINTF("========================================\r\n");
}

/*******************************************************************************
 * Log Manager Test Functions
 ******************************************************************************/

/* Test task parameters */
#define LOG_TEST_TASK_COUNT      3
#define LOG_TEST_ITERATIONS      10
#define LOG_TEST_TASK_STACK_SIZE 2048
#define LOG_TEST_TASK_PRIORITY   3

/* Test task handles */
static ql_task_t g_logTestTasks[LOG_TEST_TASK_COUNT] = {NULL};
static volatile int g_logTestCounter = 0;

/* Test task function */
static void log_test_task(void *param)
{
    int task_id = (int)(uintptr_t)param;
    int iterations = 0;

    for (int i = 0; i < LOG_TEST_ITERATIONS; i++)
    {
        iterations++;

        /* Test different log levels for different modules */
        switch (task_id)
        {
            case 0:
                LOGI_PPP("[Task-%d] PPP module test iteration %d\r\n", task_id, iterations);
                LOGD_PPP("[Task-%d] PPP debug message %d\r\n", task_id, i);
                break;
            case 1:
                LOGI_USB("[Task-%d] USB module test iteration %d\r\n", task_id, iterations);
                LOGD_USB("[Task-%d] USB debug message %d\r\n", task_id, i);
                break;
            case 2:
                LOGI_AT("[Task-%d] AT module test iteration %d\r\n", task_id, iterations);
                LOGD_AT("[Task-%d] AT debug message %d\r\n", task_id, i);
                break;
        }

        /* Small delay to allow task switching */
        ql_os_task_sleep_ms(10);
    }

    /* Test error and warning levels */
    if (task_id == 0)
    {
        LOGE_PPP("[Task-%d] This is an ERROR level test message\r\n", task_id);
        LOGW_PPP("[Task-%d] This is a WARNING level test message\r\n", task_id);
    }

    g_logTestCounter++;
    ql_os_task_delete(NULL);
}

void Network_Test_LogManager(void)
{
    PRINTF("\r\n========================================\r\n");
    PRINTF("[Test] Log Manager Test - Thread Safety & Functionality\r\n");
    PRINTF("========================================\r\n");

    g_logTestCounter = 0;

    PRINTF("\r\n--- Test 1: Single thread logging ---\r\n");
    LOGI_MAIN("Main thread test message 1\r\n");
    LOGI_MAIN("Main thread test message 2\r\n");
    LOGD_MAIN("Main thread debug message\r\n");
    LOGE_MAIN("Main thread error message\r\n");
    ql_os_task_sleep_ms(500);

    PRINTF("\r\n--- Test 2: Log level filtering ---\r\n");
    PRINTF("Setting global log level to ERROR (should only show ERROR)\r\n");
    Log_SetLevel(LOG_LEVEL_ERROR);
    LOGI_MAIN("This INFO message should NOT appear\r\n");
    LOGD_MAIN("This DEBUG message should NOT appear\r\n");
    LOGW_MAIN("This WARNING message should NOT appear\r\n");
    LOGE_MAIN("This ERROR message SHOULD appear\r\n");
    ql_os_task_sleep_ms(500);

    PRINTF("\r\nRestoring log level to INFO\r\n");
    Log_SetLevel(LOG_LEVEL_INFO);
    LOGI_MAIN("This INFO message SHOULD appear\r\n");
    ql_os_task_sleep_ms(500);

    PRINTF("\r\n--- Test 3: Module level control ---\r\n");
    PRINTF("Disabling USB module logs\r\n");
    Log_SetModuleEnable(LOG_MODULE_USB, false);
    LOGI_USB("This USB message should NOT appear\r\n");
    LOGI_PPP("This PPP message SHOULD appear\r\n");
    ql_os_task_sleep_ms(500);

    PRINTF("Re-enabling USB module logs\r\n");
    Log_SetModuleEnable(LOG_MODULE_USB, true);
    LOGI_USB("This USB message SHOULD appear\r\n");
    ql_os_task_sleep_ms(500);

    PRINTF("\r\n--- Test 4: Multi-threaded concurrent logging (Thread Safety) ---\r\n");
    PRINTF("Creating %d tasks for concurrent logging...\r\n", LOG_TEST_TASK_COUNT);

    /* Create multiple tasks that will log simultaneously */
    for (int i = 0; i < LOG_TEST_TASK_COUNT; i++)
    {
        if (ql_os_task_create(&g_logTestTasks[i], LOG_TEST_TASK_STACK_SIZE, LOG_TEST_TASK_PRIORITY,
                             "log_test", log_test_task, (void*)(uintptr_t)i) != QL_OS_OK)
        {
            PRINTF("Failed to create log test task %d\r\n", i);
        }
        else
        {
            PRINTF("Created log test task %d\r\n", i);
        }
    }

    /* Wait for all tasks to complete */
    PRINTF("Waiting for all tasks to complete...\r\n");
    int timeout = 50; /* 5 seconds timeout */
    while (g_logTestCounter < LOG_TEST_TASK_COUNT && timeout > 0)
    {
        ql_os_task_sleep_ms(100);
        timeout--;
    }

    if (timeout > 0)
    {
        PRINTF("All %d tasks completed successfully\r\n", LOG_TEST_TASK_COUNT);
    }
    else
    {
        PRINTF("Timeout waiting for tasks (completed: %d/%d)\r\n",
               g_logTestCounter, LOG_TEST_TASK_COUNT);
    }

    PRINTF("\r\n--- Test 5: High-frequency logging stress test ---\r\n");
    PRINTF("Performing 100 rapid log calls...\r\n");
    for (int i = 0; i < 100; i++)
    {
        LOGI_MAIN("Stress test iteration %d\r\n", i);
        if (i % 10 == 0)
        {
            ql_os_task_sleep_ms(10); /* Small pause every 10 iterations */
        }
    }

    PRINTF("\r\n========================================\r\n");
    PRINTF("Log Manager Test Completed\r\n");
    PRINTF("If you see clean, non-mixed log output above, thread safety is working!\r\n");
    PRINTF("========================================\r\n");
}