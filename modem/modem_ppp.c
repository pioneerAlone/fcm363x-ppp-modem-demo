/*
 * Copyright 2025 NXP
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#define LOG_ENABLE 1
#include "modem_ppp.h"
#include "modem_at.h"
#include "modem_manager.h"
#include "log_manager.h"
#include "fsl_debug_console.h"
#include "ql_os.h"
#include "ql_error.h"

#include "fsl_common.h"  /* For DisableGlobalIRQ/EnableGlobalIRQ */

#include "lwip/netif.h"
#include "lwip/dns.h"
#include "lwip/tcpip.h"
#include "netif/ppp/ppp.h"
#include "netif/ppp/ppp_impl.h"
#include "netif/ppp/pppos.h"

#include <stdio.h>
#include <string.h>
#include <stdint.h>

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*! @brief PPP dial command */
#define PPP_DIAL_COMMAND    "ATD*99#"

/*! @brief PPP RX buffer size - matches USB bulk endpoint wMaxPacketSize (512 bytes)
 * Quectel EG915Q MODEM interface (Interface 3) bulk endpoints support 512 bytes MPS.
 * Using 512 bytes matches the device descriptor and improves RX efficiency.
 */
#define PPP_RX_BUF_SIZE     512

/*! @brief PPP receive task stack size */
#define PPP_RX_TASK_STACK_SIZE  4096

/*! @brief PPP receive task priority */
#define PPP_RX_TASK_PRIORITY    (4)

/*! @brief PPP output buffer size */
#define PPP_TX_BUF_SIZE     1024

/*! @brief PPP RX queue size - number of packets that can be queued */
#define PPP_RX_QUEUE_SIZE   32

/* Flow control watermark - pause RX when queue usage exceeds this threshold */
#define PPP_RX_QUEUE_WATERMARK   28  /* 87.5% of 32 - trigger backpressure */

/*******************************************************************************
 * Debug function for EHCI tracing
 ******************************************************************************/
void debug_print_stop_async(const char *caller)
{
    LOGD_PPP("StopAsync called from: %s", caller);
}

void debug_print_stop_async_with_addr(uint32_t addr)
{
    LOGD_PPP("StopAsync called from addr: 0x%08X", addr);
}

void debug_print_qh_deinit(const char *func_name)
{
    LOGD_PPP("QhQtdListDeinit called from: %s", func_name);
}

void debug_print_ehci_bulk_transfer(uint32_t results, uint32_t overlay, uint32_t len, uint32_t qh_link, uint8_t dir)
{
    /* dir: USB_IN=1, USB_OUT=0 */
    LOGD_PPP("Bulk%s: results=0x%08X, overlay=0x%08X, len=%d, qh_link=0x%08X",
           (dir == 1) ? "In" : "Out", results, overlay, len, qh_link);
}

/*******************************************************************************
 * Variables
 ******************************************************************************/

static bool s_PppInitialized = false;
static ppp_state_t s_PppState = kPppState_Idle;
static ppp_config_t s_PppConfig = {0};
static ppp_status_callback_t s_StatusCallback = NULL;
static void *s_CallbackParam = NULL;
static ppp_pcb *s_PppPcb = NULL;
static struct netif s_PppNetif;

/* PPP RX task handle */
static ql_task_t s_PppRxTaskHandle = NULL;

/* USB transfer state */
static volatile bool s_PppTxPending = false;
static volatile bool s_PppRxPending = false;
static volatile uint32_t s_PppRxPendingTick = 0;  /* Track when RX was set to pending */
static volatile usb_status_t s_PppTxStatus = kStatus_USB_Error;

/* TX/RX buffers */
static uint8_t s_PppRxBuffer[PPP_RX_BUF_SIZE];
static uint8_t s_PppTxBuffer[PPP_TX_BUF_SIZE];
static volatile uint16_t s_PppTxLen = 0;

/* Semaphore for TX completion */
static ql_sem_t s_PppTxSemaphore = NULL;

/* USB mutex for serializing TX/RX operations */
static ql_mutex_t s_PppUsbMutex = NULL;

/* RX queue for safe data transfer from ISR to task context */
static ql_queue_t s_PppRxQueue = NULL;

/* RX packet pool - each packet has its own buffer and length */
static struct {
    uint8_t data[PPP_RX_BUF_SIZE];
    uint32_t length;
} s_PppRxPacketPool[PPP_RX_QUEUE_SIZE];
static uint8_t s_PppRxPacketPoolIndex = 0;

/* PPP frame reassembly length counter */
static uint32_t s_PppFrameBufferLen = 0;

/* Flag to indicate PPP is running */
static volatile bool s_PppRunning = false;

/* Buffer statistics for flow control between USB and LwIP */
static volatile uint32_t s_PppRxQueueHighWaterMark = 0;  /* Maximum queue usage */
static volatile uint32_t s_PppRxDropCount = 0;            /* Packets dropped due to queue full */
static volatile uint32_t s_PppRxTransferFailCount = 0;    /* USB transfer failures */
static volatile bool s_PppRxPaused = false;               /* Flow control: pause USB RX */
static volatile bool s_PppRxNeedsStallClear = false;      /* Flag: need to clear stall in task */
static volatile bool s_PppRxNeedsRetry = false;           /* Flag: need to restart RX in task after error */
static volatile bool s_PppRxNeedsRestart = false;         /* Flag: need to restart RX in task (after successful RX) */
static volatile uint32_t s_PppRxQueueUsage = 0;           /* Current queue usage for backpressure */
static volatile uint32_t s_PppTxCompleteTick = 0;          /* Timestamp of last TX completion for RX delay */
static volatile bool s_PppTxJustCompleted = false;         /* Flag: TX just completed, need delay before RX */
static volatile uint32_t s_PppInvalidDataCount = 0;       /* Count of invalid PPP frames (non-0x7E start) */

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

static void ModemPPP_StatusCallback(ppp_pcb *pcb, int errCode, void *ctx);
static uint32_t ModemPPP_OutputCallback(ppp_pcb *pcb, const void *data, uint32_t len, void *ctx);
static void ModemPPP_RxTask(void *param);
static void ModemPPP_TxCallback(void *param, uint8_t *buffer, uint32_t length, usb_status_t status);
static void ModemPPP_RxCallback(void *param, uint8_t *buffer, uint32_t length, usb_status_t status);
static modem_at_result_t PPP_AT_SendCommand(const char *command, char *response, uint16_t responseSize, uint32_t timeoutMs);
static void ModemPPP_ProcessReceivedData(uint8_t *data, uint32_t length);

/*******************************************************************************
 * Code
 ******************************************************************************/

/*!
 * @brief Process received data and reassemble PPP frames.
 * 
 * This function handles USB FS packet fragmentation where PPP frames
 * may be split across multiple USB packets (max 64 bytes each).
 * 
 * PPP frames are delimited by 0x7E at both start and end.
 * This function buffers incoming data and extracts complete frames.
 * 
 * @param data Pointer to received data from USB
 * @param length Length of received data
 */
static void ModemPPP_ProcessReceivedData(uint8_t *data, uint32_t length)
{
    if (length == 0 || data == NULL || s_PppPcb == NULL)
    {
        return;
    }
    
    /* Debug: Check for PPP frame boundaries */
    static uint32_t rxFrameCount = 0;
    static uint32_t rxTotalBytes = 0;
    rxFrameCount++;
    rxTotalBytes += length;
    
    /* Count 0x7E flags in data */
    int flagCount = 0;
    int flagPositions[8] = {0};
    int flagIdx = 0;
    for (uint32_t i = 0; i < length && flagIdx < 8; i++) {
        if (data[i] == 0x7E) {
            if (flagIdx < 8) flagPositions[flagIdx] = (int)i;
            flagCount++;
            flagIdx++;
        }
    }
    
    /* RX debugging - only enabled at VERBOSE level */
    LOGV_PPP("RX#%u: len=%u, flags=%d at [", rxFrameCount, length, flagCount);
    for (int j = 0; j < flagIdx && j < 4; j++) {
        PRINTF("%d ", flagPositions[j]);
    }
    PRINTF("]\r\n");
    
    /* Check if data starts with 0x7E (flag) */
    
        if (data[0] != 0x7E) {
    
            /* This is not a valid PPP frame start, but don't delay or pause
    
             * Just count it for statistics and let LwIP handle it
    
             * LwIP's pppos_input() will ignore invalid frames automatically
    
             */
    
            s_PppInvalidDataCount++;
    
            
    
            /* Log warning only for first few invalid frames to avoid log flooding */
    
            if (s_PppInvalidDataCount <= 5) {
    
                LOGW_PPP("Invalid PPP frame (non-0x7E start): 0x%02X (count=%lu)\r\n", 
    
                       data[0], s_PppInvalidDataCount);
    
            }
    
        }
    
    /* Try to parse IP packet if this is IP data */
    uint32_t ipOffset = 0;
    
    /* Skip PPP frame markers */
    if (length > 0 && data[0] == 0x7E) {
        ipOffset = 1;
    }
    
    /* Skip PPP address/control (FF 03) */
    if (length > ipOffset + 2 && data[ipOffset] == 0xFF && data[ipOffset + 1] == 0x03) {
        ipOffset += 2;
    }
    
    /* Skip protocol field (00 21 for compressed IP) */
    if (length > ipOffset + 2 && data[ipOffset] == 0x00 && data[ipOffset + 1] == 0x21) {
        ipOffset += 2;
    }
    
    /* Check for IPv4 header */
    if (length > ipOffset + 20) {
        uint8_t ipVersion = (data[ipOffset] >> 4) & 0x0F;
        uint8_t ipHeaderLen = (data[ipOffset] & 0x0F) * 4;
        uint8_t ipProtocol = data[ipOffset + 9];
        uint32_t srcIP = *(uint32_t*)(data + ipOffset + 12);
        uint32_t dstIP = *(uint32_t*)(data + ipOffset + 16);
        
        if (ipVersion == 4) {
            const char *protocolStr = "UNKNOWN";
            if (ipProtocol == 1) protocolStr = "ICMP";
            else if (ipProtocol == 6) protocolStr = "TCP";
            else if (ipProtocol == 17) protocolStr = "UDP";
            
            /* IP addresses are in network byte order (big-endian)
             * 0x08 0x08 0x08 0x08 = 8.8.8.8
             * 0x0A 0x14 0xB1 0x82 = 10.20.177.130
             */
            LOGV_PPP("IP: ver=%d, proto=%s(%d), src=%u.%u.%u.%u, dst=%u.%u.%u.%u\r\n",
                   ipVersion, protocolStr, ipProtocol,
                   data[ipOffset + 12], data[ipOffset + 13], data[ipOffset + 14], data[ipOffset + 15],
                   data[ipOffset + 16], data[ipOffset + 17], data[ipOffset + 18], data[ipOffset + 19]);
            
            /* If ICMP, show ICMP type */
            if (ipProtocol == 1 && length > ipOffset + ipHeaderLen + 1) {
                uint8_t icmpType = data[ipOffset + ipHeaderLen];
                const char *icmpTypeStr = "UNKNOWN";
                if (icmpType == 0) icmpTypeStr = "Echo Reply";
                else if (icmpType == 3) icmpTypeStr = "Dest Unreachable";
                else if (icmpType == 8) icmpTypeStr = "Echo Request";
                else if (icmpType == 11) icmpTypeStr = "Time Exceeded";
                
                LOGV_PPP("ICMP: type=%s(%d)\r\n", icmpTypeStr, icmpType);
            }
        }
    }
    
    /* Use pppos_input instead of pppos_input_tcpip to avoid threading issues
     * pppos_input processes the data synchronously in the current context
     * This helps avoid potential race conditions between USB task and TCP/IP thread
     */
    
    /* Reset invalid data counter if this is a valid PPP frame (starts with 0x7E)
     * LwIP will handle invalid frames, so we just track statistics
     */
    if (data[0] == 0x7E) {
        s_PppInvalidDataCount = 0;  /* Reset counter on valid frame */
    }
    
    pppos_input(s_PppPcb, data, (int)length);
}

/*!
 * @brief PPP phase notification callback from LwIP.
 */
static void ModemPPP_PhaseCallback(ppp_pcb *pcb, u8_t phase, void *ctx)
{
    (void)pcb;
    (void)ctx;
    
    const char *phaseStr;
    switch (phase)
    {
        case PPP_PHASE_DEAD:        phaseStr = "DEAD"; break;
        case PPP_PHASE_MASTER:      phaseStr = "MASTER"; break;
        case PPP_PHASE_HOLDOFF:     phaseStr = "HOLDOFF"; break;
        case PPP_PHASE_INITIALIZE:  phaseStr = "INITIALIZE"; break;
        case PPP_PHASE_SERIALCONN:  phaseStr = "SERIALCONN"; break;
        case PPP_PHASE_DORMANT:     phaseStr = "DORMANT"; break;
        case PPP_PHASE_ESTABLISH:   phaseStr = "ESTABLISH (LCP)"; break;
        case PPP_PHASE_AUTHENTICATE: phaseStr = "AUTHENTICATE"; break;
        case PPP_PHASE_CALLBACK:    phaseStr = "CALLBACK"; break;
        case PPP_PHASE_NETWORK:     phaseStr = "NETWORK (IPCP)"; break;
        case PPP_PHASE_RUNNING:     phaseStr = "RUNNING"; break;
        case PPP_PHASE_TERMINATE:   phaseStr = "TERMINATE"; break;
        case PPP_PHASE_DISCONNECT:  phaseStr = "DISCONNECT"; break;
        default:                    phaseStr = "UNKNOWN"; break;
    }
    
    PRINTF("[PPP] Phase changed: %s\r\n", phaseStr);
}

/*!
 * @brief PPP status callback from LwIP.
 */
static void ModemPPP_StatusCallback(ppp_pcb *pcb, int errCode, void *ctx)
{
    (void)pcb;
    (void)ctx;

    switch (errCode)
    {
        case PPPERR_NONE:
            LOGI_PPP("\r\n[PPP] ========== CONNECTED ==========\r\n");
            s_PppState = kPppState_Connected;
#if LWIP_IPV4
            LOGI_PPP("[PPP] Local IP:  %s\r\n", ip4addr_ntoa(netif_ip4_addr(&s_PppNetif)));
            LOGI_PPP("[PPP] Gateway:   %s\r\n", ip4addr_ntoa(netif_ip4_gw(&s_PppNetif)));
            LOGI_PPP("[PPP] Netmask:   %s\r\n", ip4addr_ntoa(netif_ip4_netmask(&s_PppNetif)));
#endif
#if LWIP_DNS
            {
                const ip_addr_t *dns1 = dns_getserver(0);
                const ip_addr_t *dns2 = dns_getserver(1);
                PRINTF("[PPP] DNS1:      %s\r\n", ipaddr_ntoa(dns1));
                PRINTF("[PPP] DNS2:      %s\r\n", ipaddr_ntoa(dns2));
            }
#endif
            /* CRITICAL: Bring up PPP interface and set as default route */
            netif_set_up(&s_PppNetif);
            netif_set_default(&s_PppNetif);
            LOGI_PPP("Network interface enabled and set as default\r\n");
            
            /* IMPORTANT: Give modem time to stabilize after IPCP negotiation
             * The modem's USB endpoint needs time to transition from PPP control
             * to IP data mode. Without this delay, the first IP packets may cause
             * stall conditions on the Bulk IN endpoint.
             */
            LOGI_PPP("Waiting for modem to stabilize (2s)...\r\n");
            ql_os_task_sleep_ms(2000);
            
            LOGI_PPP("Modem ready for IP traffic\r\n");

            PRINTF("[PPP] ================================\r\n\r\n");
            break;

        case PPPERR_CONNECT:
            LOGE_PPP("Connection lost\r\n");
            s_PppRunning = false;
            s_PppState = kPppState_Error;
            break;

        case PPPERR_AUTHFAIL:
            LOGE_PPP("Authentication failed\r\n");
            s_PppRunning = false;
            s_PppState = kPppState_Error;
            break;

        case PPPERR_PROTOCOL:
            LOGE_PPP("Protocol error\r\n");
            s_PppRunning = false;
            s_PppState = kPppState_Error;
            break;

        case PPPERR_USER:
            LOGE_PPP("Disconnected by user\r\n");
            s_PppRunning = false;
            s_PppState = kPppState_Idle;
            break;

        case PPPERR_PEERDEAD:
            LOGE_PPP("Peer not responding\r\n");
            s_PppRunning = false;
            s_PppState = kPppState_Error;
            break;

        default:
            LOGE_PPP("Error code: %d\r\n", errCode);
            s_PppRunning = false;
            s_PppState = kPppState_Error;
            break;
    }

    if (s_StatusCallback != NULL)
    {
        s_StatusCallback(s_PppState, s_CallbackParam);
    }
}

/*!
 * @brief USB TX completion callback.
 */
static void ModemPPP_TxCallback(void *param, uint8_t *buffer, uint32_t length, usb_status_t status)
{
    (void)param;
    (void)buffer;
    (void)length;

    /* Debug: log TX completion with timestamp for timing analysis */
    static uint32_t txCbCount = 0;
    txCbCount++;
    
    /* Mark TX as completed and record timestamp for RX delay */
    s_PppTxJustCompleted = true;
    s_PppTxCompleteTick = ql_os_uptime_ms();
    
    if (txCbCount <= 10) {
        LOGD_PPP("TX_CB#%u: status=0x%X, rxPending=%d, tick=%lu\r\n", 
               txCbCount, status, s_PppRxPending, s_PppTxCompleteTick);
    }
    
    if (status != kStatus_USB_Success)
    {
        LOGE_PPP("TX error: 0x%X\r\n", status);
    }
    
    s_PppTxStatus = status;
    s_PppTxPending = false;
    
    /* Check if this callback is for PPP_AT_SendCommand */
    if (param != NULL)
    {
        volatile bool *txCompletePtr = (volatile bool *)param;
        *txCompletePtr = true;
    }

    if (s_PppTxSemaphore != NULL)
    {
        ql_os_semaphore_release(s_PppTxSemaphore);
    }
}

/*!
  * @brief Send AT command via PPP interface in command mode.
  *
  * This function is used to send dial commands (ATD*99#) on the PPP interface.
  * Interface 3 supports AT commands in command mode before ATD*99#, and automatically
  * switches to data mode after receiving CONNECT response.
 * 
 * @param command      AT command string.
 * @param response     Buffer to store response.
 * @param responseSize Response buffer size.
 * @param timeoutMs    Timeout in milliseconds.
 * 
 * @return AT command result.
 */
static modem_at_result_t PPP_AT_SendCommand(const char *command, char *response, uint16_t responseSize, uint32_t timeoutMs)
{
    usb_status_t status;
    char cmdBuffer[256];
    volatile bool txComplete = false;
    volatile bool rxComplete = false;
    volatile uint32_t responseLen = 0;
    uint8_t rxBuffer[MODEM_AT_RESPONSE_BUF_SIZE];
    
    if (command == NULL || (responseSize > 0 && response == NULL))
    {
        return kModemAt_InvalidParam;
    }
    
    /* Build AT command with \r\n */
    /* Check if command already starts with "AT" to avoid duplication */
    uint16_t cmdLen;
    if (strncmp(command, "AT", 2) == 0)
    {
        /* Command already has AT prefix, just add \r\n */
        cmdLen = snprintf(cmdBuffer, sizeof(cmdBuffer), "%s\r\n", command);
    }
    else
    {
        /* Add AT prefix */
        cmdLen = snprintf(cmdBuffer, sizeof(cmdBuffer), "AT%s\r\n", command);
    }
    
    if (cmdLen >= sizeof(cmdBuffer))
    {
        LOGE_PPP("[PPP-AT] Command too long\r\n");
        return kModemAt_InvalidParam;
    }
    
    LOGD_PPP("[PPP-AT] Sending: %s\r\n", cmdBuffer);
    
    /* Send command via the main interface (Interface 3)
     * This is the same interface that will be used for PPP data after dial
     */
    status = Modem_Manager_Send((uint8_t *)cmdBuffer, cmdLen,
                                 ModemPPP_TxCallback, (void *)&txComplete);
    if (status != kStatus_USB_Success)
    {
        LOGE_PPP("[PPP-AT] Send failed: 0x%X\r\n", status);
        return kModemAt_NoResponse;
    }
    
    /* Wait for TX to complete */
    uint32_t timeoutCount = 0;
    while (!txComplete && timeoutCount < timeoutMs)
    {
        ql_os_task_sleep_ms(10);
        timeoutCount += 10;
    }
    
    if (!txComplete)
    {
        LOGW_PPP("[PPP-AT] TX timeout\r\n");
        return kModemAt_Timeout;
    }
    
    /* Start receiving response via the same interface (Interface 3) */
    rxBuffer[0] = '\0';
    responseLen = 0;
    rxComplete = false;
    LOGD_PPP("[PPP-AT] Starting receive request...\r\n");
    status = Modem_Manager_Recv(rxBuffer, sizeof(rxBuffer) - 1,
                                 ModemPPP_RxCallback, (void *)&rxComplete);
    if (status != kStatus_USB_Success)
    {
        LOGE_PPP("[PPP-AT] Recv start failed: 0x%X\r\n", status);
        return kModemAt_NoResponse;
    }
    LOGD_PPP("[PPP-AT] Receive request submitted successfully\r\n");
    
    /* Wait for response with timeout */
    timeoutCount = 0;
    while (!rxComplete && timeoutCount < timeoutMs)
    {
        ql_os_task_sleep_ms(10);
        timeoutCount += 10;
    }
    
    if (!rxComplete)
    {
        LOGW_PPP("[PPP-AT] RX timeout\r\n");
        return kModemAt_Timeout;
    }
    
    /* Process response */
    if (response != NULL && responseSize > 0)
    {
        /* Copy response to user buffer */
        uint16_t copyLen = (responseLen < responseSize) ? responseLen : responseSize;
        memcpy(response, rxBuffer, copyLen);
        response[copyLen] = '\0';
        
        LOGD_PPP("[PPP-AT] Response: %s\r\n", response);
    }
    
    /* Parse response for result */
    if (strstr((char *)rxBuffer, "OK") != NULL)
    {
        /* Check if this is CONNECT response for dial command */
        if (strstr((char *)rxBuffer, "CONNECT") != NULL)
        {
            LOGI_PPP("[PPP-AT] >>> CONNECT received - entering PPP mode <<<\r\n");
        }
        return kModemAt_Ok;
    }
    else if (strstr((char *)rxBuffer, "ERROR") != NULL)
    {
        return kModemAt_Error;
    }
    else if (strstr((char *)rxBuffer, "+CME ERROR:") != NULL)
    {
        return kModemAt_CmeError;
    }
    else if (strstr((char *)rxBuffer, "+CMS ERROR:") != NULL)
    {
        return kModemAt_CmsError;
    }
    else if (strlen((char *)rxBuffer) == 0)
    {
        return kModemAt_NoResponse;
    }
    
    /* CONNECT without OK - still treat as success for dial commands */
    if (strstr((char *)rxBuffer, "CONNECT") != NULL)
    {
        LOGI_PPP("[PPP-AT] >>> CONNECT received - entering PPP mode <<<\r\n");
        return kModemAt_Ok;
    }
    
    return kModemAt_Ok;  /* Default to OK for other responses */
}

/*!
 * @brief USB RX completion callback.
 * 
 * IMPORTANT: This callback runs in USB Host ISR context!
 * Keep it minimal - just copy data to queue and return.
 * 
 * CRITICAL: We copy data to a pre-allocated buffer from the pool and queue it.
 * This prevents issues where USB driver might modify the buffer before LwIP
 * processes it, or where the callback is called multiple times with the same buffer.
 */
static void ModemPPP_RxCallback(void *param, uint8_t *buffer, uint32_t length, usb_status_t status)
{
    /* Debug logging for timing analysis */
    static uint32_t rxErrLogCount = 0;
    rxErrLogCount++;
    if (status != kStatus_USB_Success && status != kStatus_USB_TransferCancel)
    {
        /* Log detailed error info including TX state */
        LOGD_PPP("RX_ERR#%u: status=0x%X, len=%d, txPending=%d, rxPending=%d\r\n", 
               rxErrLogCount, status, length, s_PppTxPending, s_PppRxPending);
    }
    else if (status == kStatus_USB_Success)
    {
        /* Only log first few successful RX packets */
        static uint32_t rxLogCount = 0;
        rxLogCount++;
        if (rxLogCount <= 5) {
            LOGD_PPP("RX_CB: len=%d\r\n", length);
        }
        /* RX successful - clear TX just completed flag as things are working */
        if (s_PppTxJustCompleted)
        {
            uint32_t currentTick = ql_os_uptime_ms();
            LOGD_PPP("RX success after TX: took %lums\r\n", currentTick - s_PppTxCompleteTick);
            s_PppTxJustCompleted = false;
        }
    }
    s_PppRxPending = false;

    /* Check if this is for PPP_AT_SendCommand (dialing phase) */
    if (param != NULL)
    {
        volatile bool *rxCompletePtr = (volatile bool *)param;
        *rxCompletePtr = true;
        return;  /* Don't process PPP data during AT command phase */
    }

    if (status == kStatus_USB_Success && length > 0 && s_PppRxQueue != NULL && s_PppRunning)
    {
        /* Get a packet from the pool - protect with atomic operations */
        uint8_t poolIdx;
        uint32_t intState = DisableGlobalIRQ();
        
        /* Get a packet from the pool atomically */
        poolIdx = s_PppRxPacketPoolIndex;
        s_PppRxPacketPoolIndex = (s_PppRxPacketPoolIndex + 1) % PPP_RX_QUEUE_SIZE;
        
        /* Copy data to avoid USB driver modifying it */
        if (length <= PPP_RX_BUF_SIZE)
        {
            /* Copy data with interrupts disabled to prevent corruption */
            memcpy(s_PppRxPacketPool[poolIdx].data, buffer, length);
            s_PppRxPacketPool[poolIdx].length = length;
            
            /* Update queue usage for flow control */
            s_PppRxQueueUsage++;
            if (s_PppRxQueueUsage > s_PppRxQueueHighWaterMark)
            {
                s_PppRxQueueHighWaterMark = s_PppRxQueueUsage;
            }
            
            /* Check for backpressure */
            if (s_PppRxQueueUsage >= PPP_RX_QUEUE_WATERMARK)
            {
                s_PppRxPaused = true;
                LOGD_PPP("RX watermark reached (%lu >= %d), pausing RX\r\n", 
                       s_PppRxQueueUsage, PPP_RX_QUEUE_WATERMARK);
            }
        }
        EnableGlobalIRQ(intState);
        
                /* Queue the packet index for processing in task context */
        
                if (length <= PPP_RX_BUF_SIZE)
        
                {
        
                    /* Validate queue handle before using it */
        
                    if (s_PppRxQueue != NULL)
        
                    {
        
                        ql_ret_t ret = ql_os_queue_release(s_PppRxQueue, &poolIdx, QL_NO_WAIT);
        
                        if (ret != QL_RET_OK)
        
                        {
        
                            /* Queue is full or other error - enable backpressure instead of dropping
        
                             * Let USB transfer retry/wait, don't lose data */
        
                            intState = DisableGlobalIRQ();
        
                            s_PppRxPaused = true;
        
                            s_PppRxDropCount++;
        
                            if (s_PppRxQueueUsage > 0)
        
                            {
        
                                s_PppRxQueueUsage--;  /* Decrement since we couldn't queue */
        
                            }
        
                            EnableGlobalIRQ(intState);
        
                            
        
                                                        if (ret == QL_GENERAL_ERROR)
        
                            
        
                                                        {
        
                            
        
                                                            LOGW_PPP("RX queue full (timeout) - enabling backpressure (dropped=%lu)\r\n", s_PppRxDropCount);
        
                            
        
                                                        }
        
                            
        
                                                        else
        
                            
        
                                                        {
        
                            
        
                                                            LOGW_PPP("RX queue error 0x%X - enabling backpressure (dropped=%lu)\r\n", (unsigned int)ret, s_PppRxDropCount);
        
                            }
        
                        }
        
                    }
        
                    else
        
                    {
        
                        PRINTF("[PPP] WARNING: RX queue is NULL in callback, cannot queue data\r\n");
        
                        /* Update queue usage counter to account for the fact we couldn't queue */
        
                        intState = DisableGlobalIRQ();
        
                        s_PppRxDropCount++;
        
                        if (s_PppRxQueueUsage > 0)
        
                        {
        
                            s_PppRxQueueUsage--;  /* Decrement since we couldn't queue */
        
                        }
        
                        EnableGlobalIRQ(intState);
        
                    }
        
                }
        
                else
        
                {
        
                    PRINTF("[PPP] RX packet too large: %d bytes\r\n", length);
        
                }
        
        /* Do NOT restart RX in callback - this runs in ISR context!
         * Calling USB functions from ISR may cause issues.
         * Instead, set flag for task to restart RX in task context.
         * The task will check this flag and restart RX.
         */
        if (status == kStatus_USB_Success && !s_PppRxPaused && s_PppRunning)
        {
            /* Set flag for task to restart RX */
            s_PppRxNeedsRestart = true;
        }
    }
    else if (status == kStatus_USB_TransferCancel)
    {
        /* Transfer was cancelled - this should NOT happen in normal PPP operation! */
        LOGD_PPP("RX CANCELLED - indicates USB cancel was called!\r\n");
    }
    else if (status != kStatus_USB_Success)
    {
        s_PppRxTransferFailCount++;
        uint32_t currentTick = ql_os_uptime_ms();
        uint32_t timeSinceTx = s_PppTxJustCompleted ? (currentTick - s_PppTxCompleteTick) : 0;
        LOGW_PPP("RX error: 0x%X, len=%d (failCount=%lu), timeSinceTx=%lums, txJustCompleted=%d\r\n",
           status, length, s_PppRxTransferFailCount, timeSinceTx, s_PppTxJustCompleted);
    }

    /* Handle error - set flag for task to restart RX, don't restart in callback
     * This avoids potential issues with calling USB functions from callback context
     */
    if (s_PppRunning)
    {
        if (status == kStatus_USB_TransferStall)
        {
            LOGW_PPP("RX stall detected (0x%X), will clear stall in task\r\n", status);
            s_PppRxNeedsStallClear = true;
        }
        else if (status == kStatus_USB_TransferFailed)
        {
            /* Transfer failed (0x0B) is NOT a stall - it's a hardware transfer error
             * Just set flag for task to retry, don't do heavy processing in callback */
            /* Clear TX completion flag - error occurred, reset for next TX */
            if (s_PppTxJustCompleted)
            {
                uint32_t timeSinceTx = ql_os_uptime_ms() - s_PppTxCompleteTick;
                LOGD_PPP("RX failed after TX: timeSinceTx=%lums, clearing tx flag\r\n", timeSinceTx);
                s_PppTxJustCompleted = false;
            }
            LOGW_PPP("RX transfer failed (0x%X) - will restart in task\r\n", status);
            /* Mark that RX needs restart after error */
            s_PppRxNeedsRetry = true;
            /* Note: TX just completed - task will handle clearing flags */
        }
    }
}

/*!
 * @brief PPP output callback - send data to modem via USB.
 * 
 * IMPORTANT: This function is called from LwIP tcpip thread context.
 * It should NOT call any USB cancel operations, as that would stop
 * all bulk transfers including PPP RX.
 */
static uint32_t ModemPPP_OutputCallback(ppp_pcb *pcb, const void *data, uint32_t len, void *ctx)
{
    (void)pcb;
    (void)ctx;
    uint32_t sent = 0;
    uint32_t remaining = len;
    const uint8_t *pData = (const uint8_t *)data;
    usb_status_t status;

    if (!s_PppRunning || len == 0)
    {
        return 0;
    }

    /* Debug: log first TX packet only to reduce overhead */
    static uint32_t txCallCount = 0;
    txCallCount++;
    if (txCallCount <= 3) {
        LOGD_PPP("Output#%u: len=%d\r\n", txCallCount, len);
    }

    /* Check if TX frame starts with 0x7E (PPP frame marker) - debug first few only */
    if (txCallCount <= 3 && len >= 2) {
        const uint8_t *txData = (const uint8_t *)data;
        LOGD_PPP("TX Frame: start=0x%02X, end=0x%02X\r\n", txData[0], txData[len-1]);
    }

    /* Send data in chunks if needed - SYNCHRONOUSLY */
    /* Note: TX and RX should be independent on USB Bulk endpoints */
    static uint32_t txPacketCount = 0;
    
    while (remaining > 0 && s_PppRunning)
    {
        uint32_t chunkSize = (remaining > PPP_TX_BUF_SIZE) ? PPP_TX_BUF_SIZE : remaining;

        /* Wait for previous TX to complete (should not happen, but just in case) */
        int waitCount = 0;
        while (s_PppTxPending && s_PppRunning && waitCount < 50)
        {
            ql_os_task_sleep_ms(10);
            waitCount++;
        }
        
        if (s_PppTxPending)
        {
            PRINTF("[PPP] TX still pending after timeout\r\n");
            s_PppTxPending = false;  /* Force clear */
        }

        if (!s_PppRunning)
        {
            break;
        }

        /* Copy data to TX buffer */
        memcpy(s_PppTxBuffer, pData + sent, chunkSize);
        
        /* DEBUG: Parse and display IP packet information for TX */
        txPacketCount++;
        uint8_t *txData = s_PppTxBuffer;
        uint32_t txOffset = 0;
        
        /* Skip PPP frame markers */
        if (txData[0] == 0x7E) {
            txOffset = 1;
        }
        if (chunkSize > txOffset + 2 && txData[txOffset] == 0xFF && txData[txOffset+1] == 0x03) {
            txOffset += 2;
        }
        
        /* Check for IP protocol (0x21 in PPP) */
        if (chunkSize > txOffset + 1 && txData[txOffset] == 0x21) {
            txOffset++;
            
            /* Parse IP header */
            if (chunkSize > txOffset + 20) {
                uint8_t ipProtocol = txData[txOffset + 9];
                uint32_t srcIP = *(uint32_t*)(txData + txOffset + 12);
                uint32_t dstIP = *(uint32_t*)(txData + txOffset + 16);

                const char *protocolStr = "UNKNOWN";
                if (ipProtocol == 1) protocolStr = "ICMP";
                else if (ipProtocol == 6) protocolStr = "TCP";
                else if (ipProtocol == 17) protocolStr = "UDP";

                LOGD_PPP("TX#%u: proto=%s(%d), src=%lu.%lu.%lu.%lu, dst=%lu.%lu.%lu.%lu\r\n",
                       txPacketCount, protocolStr, ipProtocol,
                       (srcIP >> 24) & 0xFF, (srcIP >> 16) & 0xFF, (srcIP >> 8) & 0xFF, srcIP & 0xFF,
                       (dstIP >> 24) & 0xFF, (dstIP >> 16) & 0xFF, (dstIP >> 8) & 0xFF, dstIP & 0xFF);

                /* If ICMP, show ICMP type */
                if (ipProtocol == 1 && chunkSize > txOffset + 21) {
                    uint8_t icmpType = txData[txOffset + 20];
                    const char *icmpTypeStr = "UNKNOWN";
                    if (icmpType == 0) icmpTypeStr = "Echo Reply";
                    else if (icmpType == 3) icmpTypeStr = "Dest Unreachable";
                    else if (icmpType == 8) icmpTypeStr = "Echo Request";
                    else if (icmpType == 11) icmpTypeStr = "Time Exceeded";

                    LOGD_PPP("TX ICMP: type=%s(%d)\r\n", icmpTypeStr, icmpType);
                }
            }
        }
        
        s_PppTxPending = true;

        /* Send via USB Bulk OUT (PPP Interface 3) - SYNCHRONOUS */
        status = Modem_Manager_Send(s_PppTxBuffer, chunkSize,
                                     ModemPPP_TxCallback, NULL);
        if (status != kStatus_USB_Success)
        {
            PRINTF("[PPP] TX error: 0x%X\r\n", status);
            s_PppTxPending = false;
            break;
        }
        
        /* Wait for TX completion SYNCHRONOUSLY
         * Note: We don't use semaphore here to avoid blocking the tcpip thread
         * too long. Instead, we poll with a reasonable timeout.
         */
        waitCount = 0;
        while (s_PppTxPending && s_PppRunning && waitCount < 100)
        {
            ql_os_task_sleep_ms(5);
            waitCount++;
        }
        
        if (s_PppTxPending)
        {
            PRINTF("[PPP] TX completion timeout\r\n");
            s_PppTxPending = false;
            break;
        }

        sent += chunkSize;
        remaining -= chunkSize;
    }

    /* Increased delay after TX to allow modem to process large packets and prepare RX response
     * This helps reduce transfer failures (0x0B errors) after sending larger packets */
    ql_os_task_sleep_ms(20);

    return sent;
}

/*!
 * @brief PPP RX task - processes received data from USB.
 * 
 * This task:
 * 1. Continuously starts USB async receive operations
 * 2. Waits for data to arrive (via callback queuing)
 * 3. Processes queued packets by feeding them to LwIP PPP stack
 * 
 * CRITICAL: This approach ensures that:
 * - pppos_input_tcpip() is called in task context, NOT ISR context
 * - USB driver cannot modify data while LwIP is processing it
 * - Multiple callbacks with same data don't cause issues
 * - No USB cancel operations are needed (EHCI driver limitation)
 * 
 * as EHCI driver stops ALL bulk transfers when canceling ANY transfer.
 * 
 * CRITICAL: This task must start receiving BEFORE ppp_connect() is called,
 * otherwise the first TX (LCP packets) may interfere with RX.
 */
static void ModemPPP_RxTask(void *param)
{
    (void)param;
    uint8_t packetIdx = 0;
    ql_ret_t ret;
    const int MAX_CONSECUTIVE_ERRORS = 10;
    int consecutiveErrors = 0;

    PRINTF("[PPP] RX task started, using event-driven mode\r\n");
    
    /* IMPORTANT: Use event-driven mode to avoid continuous polling
     * - Only one receive request active at a time
     * - New receive request is initiated in the callback when data arrives
     * - This prevents USB transfer pool exhaustion
     */

    /* Start the first receive request - this will be renewed in the callback */
    s_PppRxPending = true;  /* Mark RX as pending BEFORE starting transfer */
    s_PppRxPendingTick = ql_os_uptime_ms();  /* Record when RX was set to pending */
    usb_status_t status = Modem_Manager_Recv(s_PppRxBuffer, PPP_RX_BUF_SIZE,
                                              ModemPPP_RxCallback, NULL);
    if (status != kStatus_USB_Success)
    {
        s_PppRxPending = false;  /* Reset on failure */
        PRINTF("[PPP] Initial RX start failed: 0x%X\r\n", status);
        return;
    }

    /* Wait for data to arrive in queue (event-driven)
     * New receive requests are initiated in the callback, not here
     */
    while (s_PppRunning)
    {
        /* Handle error recovery flags from callback - do USB operations in task context */
        if (s_PppRxNeedsStallClear)
        {
            s_PppRxNeedsStallClear = false;
            LOGD_PPP("Task: clearing stall on endpoint 0x87...\r\n");
            usb_status_t clearStatus = Modem_Manager_PPP_ClearStall(0x87);
            if (clearStatus != kStatus_USB_Success)
            {
                LOGE_PPP("Task: clear stall failed: 0x%X\r\n", clearStatus);
            }
            else
            {
                LOGD_PPP("Task: stall cleared successfully\r\n");
                /* Small delay after stall clear */
                ql_os_task_sleep_ms(5);
            }
            
            /* Restart RX after stall clear */
            if (!s_PppRxPaused && !s_PppRxPending && s_PppRunning)
            {
                PRINTF("[PPP] Task: restarting RX after stall clear...\r\n");
                s_PppRxPending = true;  /* Mark RX as pending BEFORE starting transfer */
                s_PppRxPendingTick = ql_os_uptime_ms();  /* Record when RX was set to pending */
                usb_status_t res = Modem_Manager_Recv(s_PppRxBuffer, PPP_RX_BUF_SIZE,
                                                      ModemPPP_RxCallback, NULL);
                if (res != kStatus_USB_Success)
                {
                    s_PppRxPending = false;  /* Reset on failure */
                    PRINTF("[PPP] Task: RX restart after stall clear failed: 0x%X\r\n", res);
                }
            }
        }
        else if (s_PppRxNeedsRestart)
        {
            /* Restart RX after successful RX (callback can't do USB operations) */
            s_PppRxNeedsRestart = false;
            
            if (!s_PppRxPaused && !s_PppRxPending && s_PppRunning)
            {
                PRINTF("[PPP] Task: restarting RX after successful reception...\r\n");
                s_PppRxPending = true;  /* Mark RX as pending BEFORE starting transfer */
                s_PppRxPendingTick = ql_os_uptime_ms();  /* Record when RX was set to pending */
                usb_status_t res = Modem_Manager_Recv(s_PppRxBuffer, PPP_RX_BUF_SIZE,
                                                      ModemPPP_RxCallback, NULL);
                if (res != kStatus_USB_Success)
                {
                    s_PppRxPending = false;  /* Reset on failure */
                    PRINTF("[PPP] Task: RX restart after success failed: 0x%X\r\n", res);
                }
            }
        }
        else if (s_PppRxNeedsRetry)
        {
            PRINTF("[PPP] Task: Processing RX retry request after transfer error...\r\n");
            s_PppRxNeedsRetry = false;
            
            /* Clear TX just completed flag after error */
            if (s_PppTxJustCompleted)
            {
                uint32_t timeSinceTx = ql_os_uptime_ms() - s_PppTxCompleteTick;
                PRINTF("[PPP] Task: Clearing TX flag after error (timeSinceTx=%lums)\r\n", timeSinceTx);
                s_PppTxJustCompleted = false;
            }
            
            /* Simple restart RX without complex retry logic - following official USB example patterns */
            PRINTF("[PPP] Task: restarting RX after transfer error...\r\n");
            
            /* Add small delay to allow USB system to recover before restarting */
            ql_os_task_sleep_ms(10);
            
            if (!s_PppRxPaused && !s_PppRxPending && s_PppRunning)
            {
                s_PppRxPending = true;  /* Mark RX as pending BEFORE starting transfer */
                s_PppRxPendingTick = ql_os_uptime_ms();  /* Record when RX was set to pending */
                PRINTF("[PPP] Task: Calling Modem_Manager_Recv to restart RX...\r\n");
                usb_status_t res = Modem_Manager_Recv(s_PppRxBuffer, PPP_RX_BUF_SIZE,
                                                      ModemPPP_RxCallback, NULL);
                if (res == kStatus_USB_Success)
                {
                    PRINTF("[PPP] Task: RX restart after error succeeded\r\n");
                    PRINTF("[PPP] Task: RX restarted successfully, waiting for data...\r\n");
                    
                    /* Reset error counters after successful restart */
                    consecutiveErrors = 0;
                }
                else
                {
                    s_PppRxPending = false;  /* Reset on failure */
                    PRINTF("[PPP] Task: RX restart after error failed: 0x%X\r\n", res);
                    
                    /* Increment error counter for failure */
                    consecutiveErrors++;
                }
            }
            else
            {
                PRINTF("[PPP] Task: Skipping RX restart - paused=%d, pending=%d, running=%d\r\n", 
                       s_PppRxPaused, s_PppRxPending, s_PppRunning);
                
                /* Increment error counter when we can't restart */
                consecutiveErrors++;
            }
            
            /* Check if we have too many consecutive errors */
            if (consecutiveErrors >= MAX_CONSECUTIVE_ERRORS)
            {
                PRINTF("[PPP] Task: Too many consecutive errors (%d), stopping\r\n", consecutiveErrors);
                break;
            }
        }
        
        /* DEBUG: Add this to check where the task might be getting stuck */
        static uint32_t debugLoopCount = 0;
        static uint32_t lastRxTime = 0;
        static uint32_t lastRxTick = 0;
        
        debugLoopCount++;
        
        /* Check if we're stuck in a state where RX is pending but no data is arriving */
        if (s_PppRxPending && (debugLoopCount % 10 == 0))
        {
            uint32_t currentTick = ql_os_uptime_ms();
            uint32_t timeSincePending = currentTick - s_PppRxPendingTick;
            
            /* Reduced timeout from 2000ms to 500ms for faster error recovery
             * This prevents task from blocking too long if USB task doesn't respond */
            if (timeSincePending > 500)  /* If pending for more than 500ms */
            {
                PRINTF("[PPP] WARNING: RX pending for %lums, USB task may not be responding!\r\n", timeSincePending);
                PRINTF("[PPP] Task loop count: %lu, running: %d, rxPending: %d, rxPaused: %d\r\n", 
                       debugLoopCount, s_PppRunning, s_PppRxPending, s_PppRxPaused);
                
                /* Force restart RX immediately - don't wait for callback */
                PRINTF("[PPP] Force restarting RX due to timeout (not waiting for callback)...\r\n");
                s_PppRxPending = false;  /* Reset pending flag */
                
                /* Cancel the stuck RX request and start a new one */
                PRINTF("[PPP] Canceling stuck RX request...\r\n");
                usb_status_t cancelStatus = Modem_Manager_PPP_Cancel();
                if (cancelStatus != kStatus_USB_Success)
                {
                    PRINTF("[PPP] Cancel RX failed: 0x%X\r\n", cancelStatus);
                }
                
                /* Small delay after cancel */
                ql_os_task_sleep_ms(10);
                
                /* Start new RX request immediately */
                PRINTF("[PPP] Starting new RX request after timeout...\r\n");
                s_PppRxPending = true;
                s_PppRxPendingTick = ql_os_uptime_ms();
                usb_status_t res = Modem_Manager_Recv(s_PppRxBuffer, PPP_RX_BUF_SIZE,
                                                      ModemPPP_RxCallback, NULL);
                if (res != kStatus_USB_Success)
                {
                    s_PppRxPending = false;
                    PRINTF("[PPP] RX restart after timeout failed: 0x%X\r\n", res);
                }
                else
                {
                    PRINTF("[PPP] RX restarted successfully after timeout\r\n");
                }
            }
        }
        
        if (debugLoopCount % 1000 == 0) {
            PRINTF("[PPP] Task loop count: %lu, running: %d, rxPending: %d, rxPaused: %d\r\n", 
                   debugLoopCount, s_PppRunning, s_PppRxPending, s_PppRxPaused);
        }
        
        /* Wait for packet to arrive with long timeout (1000ms)
         * This allows the task to block for longer periods when no data is available,
         * reducing CPU usage compared to short timeout polling.
         * 
         * 1000ms timeout means:
         * - Task sleeps until data arrives (normal operation)
         * - If no data for 1 second, task wakes to check exit conditions
         * - Much better than 10ms or 100ms polling
         */
        #define PPP_QUEUE_WAIT_TICKS 1000  /* 1000ms timeout - block for longer periods */
        
        /* Validate queue handle before using it */
        if (s_PppRxQueue == NULL)
        {
            PRINTF("[PPP] ERROR: RX queue is NULL, cannot continue!\r\n");
            break;  // Cannot continue without queue
        }
        
        /* Use long timeout wait - task will sleep for up to 1 second */
        ret = ql_os_queue_wait(s_PppRxQueue, &packetIdx, PPP_QUEUE_WAIT_TICKS);
        
        /* Check if we should exit the main loop */
        if (!s_PppRunning)
        {
            PRINTF("[PPP] Task: s_PppRunning is false, exiting loop\r\n");
            break;
        }
        
        /* Additional check after queue wait - if s_PppRunning became false during wait */
        if (!s_PppRunning)
        {
            PRINTF("[PPP] Task: s_PppRunning became false during queue wait, exiting loop\r\n");
            break;
        }
        
        /* Process queue result
         * - QL_RET_OK: got a packet from queue (normal operation)
         * - QL_GENERAL_ERROR: timeout (normal when no data available)
         * - Other values: actual error (need to handle)
         */
        if (ret == QL_RET_OK && packetIdx < PPP_RX_QUEUE_SIZE)
        {
            /* Safety check: ensure PPP is still running and PCB is valid */
            if (!s_PppRunning || s_PppPcb == NULL)
            {
                PRINTF("[PPP] Task: PPP not running or PCB invalid, skipping packet\r\n");
                continue;  /* Skip this packet, continue with loop */
            }
            
            /* Process the received data through frame reassembly */
            uint8_t *data = s_PppRxPacketPool[packetIdx].data;
            uint32_t length = s_PppRxPacketPool[packetIdx].length;
            
            /* Additional safety check: ensure data is valid and within bounds */
            if (data != NULL && length > 0 && length <= PPP_RX_BUF_SIZE)
            {
                LOGD_PPP("Processing RX data: len=%lu, addr=0x%p\r\n", length, data);
                
                /* Validate data pointer range to prevent memory access errors */
                    uint32_t poolBaseAddr = (uint32_t)s_PppRxPacketPool;
                    uint32_t dataAddr = (uint32_t)data;
                    uint32_t poolSize = sizeof(s_PppRxPacketPool);
                    
                    if (dataAddr >= poolBaseAddr && 
                        dataAddr < poolBaseAddr + poolSize &&
                        (dataAddr + length) <= poolBaseAddr + poolSize)
                    {
                        /* DEBUG: Print IP packet header information for diagnosis */
                        static uint32_t ipPacketCount = 0;
                        ipPacketCount++;
                        
                        /* Find IP packet start (skip PPP header: 0xFF 0x03 or 0x7E) */
                        uint8_t *ipData = data;
                        uint32_t ipOffset = 0;
                        
                        /* Skip PPP frame markers */
                        if (data[0] == 0x7E) {
                            ipOffset = 1;  /* Skip start flag */
                        }
                        if (length > ipOffset + 2 && data[ipOffset] == 0xFF && data[ipOffset+1] == 0x03) {
                            ipOffset += 2;  /* Skip PPP header */
                        }
                        
                        /* Check for IP protocol (0x21 in PPP) */
                        if (length > ipOffset + 1 && data[ipOffset] == 0x21) {
                            ipOffset++;  /* Skip PPP protocol byte */
                            
                            /* Parse IP header */
                            if (length > ipOffset + 20) {
                                uint8_t ipVersion = (data[ipOffset] >> 4) & 0x0F;
                                uint8_t ipHeaderLen = (data[ipOffset] & 0x0F) * 4;
                                uint8_t ipProtocol = data[ipOffset + 9];
                                
                                uint32_t srcIP = *(uint32_t*)(data + ipOffset + 12);
                                uint32_t dstIP = *(uint32_t*)(data + ipOffset + 16);
                                
                                const char *protocolStr = "UNKNOWN";
                                if (ipProtocol == 1) protocolStr = "ICMP";
                                else if (ipProtocol == 6) protocolStr = "TCP";
                                else if (ipProtocol == 17) protocolStr = "UDP";
                                else if (ipProtocol == 0x21) protocolStr = "IPv6";
                                
                                LOGD_PPP("IP#%u: ver=%d, proto=%s(%d), hdrLen=%d, src=%lu.%lu.%lu.%lu, dst=%lu.%lu.%lu.%lu\r\n",
                                                   ipPacketCount, ipVersion, protocolStr, ipProtocol, ipHeaderLen,
                                                   (srcIP >> 24) & 0xFF, (srcIP >> 16) & 0xFF, (srcIP >> 8) & 0xFF, srcIP & 0xFF,
                                                   (dstIP >> 24) & 0xFF, (dstIP >> 16) & 0xFF, (dstIP >> 8) & 0xFF, dstIP & 0xFF);                                
                                /* If ICMP, show ICMP type and code */
                                if (ipProtocol == 1 && length > ipOffset + ipHeaderLen + 4) {
                                    uint8_t icmpType = data[ipOffset + ipHeaderLen];
                                    uint8_t icmpCode = data[ipOffset + ipHeaderLen + 1];
                                    
                                    const char *icmpTypeStr = "UNKNOWN";
                                    if (icmpType == 0) icmpTypeStr = "Echo Reply";
                                    else if (icmpType == 3) icmpTypeStr = "Dest Unreachable";
                                    else if (icmpType == 8) icmpTypeStr = "Echo Request";
                                    else if (icmpType == 11) icmpTypeStr = "Time Exceeded";
                                    
                                    LOGD_PPP("ICMP#%u: type=%s(%d), code=%d\r\n", ipPacketCount, icmpTypeStr, icmpType, icmpCode);
                                }
                            }
                        }
                        
                        /* Process data with timeout or error handling */
                        ModemPPP_ProcessReceivedData(data, length);                    
                    PRINTF("[PPP] RX data processed successfully\r\n");
                    
                    /* Reset error counter on successful processing */
                    consecutiveErrors = 0;
                }
                else
                {
                    PRINTF("[PPP] ERROR: Invalid data pointer range! dataAddr=0x%lX, poolBase=0x%lX, poolSize=%lu\r\n",
                           dataAddr, poolBaseAddr, poolSize);
                    consecutiveErrors++;
                }
            }
            else
            {
                PRINTF("[PPP] Warning: Invalid data packet (len=%lu, data=%p, max=%d)\r\n", 
                       length, data);
            }
            
            /* Update queue usage counter */
            {
                uint32_t intState = DisableGlobalIRQ();  // Protect shared counter
                if (s_PppRxQueueUsage > 0)
                {
                    s_PppRxQueueUsage--;
                }
                else
                {
                    PRINTF("[PPP] WARNING: Queue usage underflow detected!\r\n");
                }
                EnableGlobalIRQ(intState);
            }
            
            /* Check if we should resume RX (backpressure release)
             * When queue usage drops below watermark, resume USB RX
             */
            if (s_PppRxPaused && s_PppRxQueueUsage < PPP_RX_QUEUE_WATERMARK)
            {
                s_PppRxPaused = false;
                PRINTF("[PPP] Backpressure released (usage=%lu), resuming RX\r\n", s_PppRxQueueUsage);
                
                /* Small delay before resuming RX to allow USB system to settle */
                ql_os_task_sleep_ms(5);
                
                /* Immediately start new RX request since callback might not fire */
                if (!s_PppRxPaused && !s_PppRxPending && s_PppRunning)
                {
                    s_PppRxPending = true;  /* Mark RX as pending BEFORE starting transfer */
                    s_PppRxPendingTick = ql_os_uptime_ms();  /* Record when RX was set to pending */
                    usb_status_t res = Modem_Manager_Recv(s_PppRxBuffer, PPP_RX_BUF_SIZE,
                                                          ModemPPP_RxCallback, NULL);
                    if (res != kStatus_USB_Success)
                    {
                        s_PppRxPending = false;  /* Reset on failure */
                        PRINTF("[PPP] Resume RX failed: 0x%X\r\n", res);
                    }
                    else
                    {
                        PRINTF("[PPP] RX resumed successfully after backpressure release\r\n");
                    }
                }
            }
        }
        else if ((uint32_t)ret != QL_GENERAL_ERROR)  /* QL_GENERAL_ERROR indicates timeout, which is normal */
        {
            /* Handle actual queue errors (not timeouts) */
            PRINTF("[PPP] RX queue error: 0x%X (ret=%d)\r\n", (unsigned int)ret, ret);
            
            /* Check if queue still exists and is valid */
            if (s_PppRxQueue == NULL)
            {
                PRINTF("[PPP] ERROR: RX queue is NULL!\r\n");
                break;  // Can't continue without queue
            }
            
            /* Increase consecutive error counter for actual errors (not timeouts) */
            consecutiveErrors++;
            
            if (consecutiveErrors >= MAX_CONSECUTIVE_ERRORS)
            {
                PRINTF("[PPP] Too many consecutive errors (%d), stopping\r\n", consecutiveErrors);
                s_PppRunning = false;  // Ensure running flag is false to exit main loop
                break;
            }
            
            /* Small delay before retrying to avoid busy-waiting on error */
            ql_os_task_sleep_ms(10);
        }
        else
        {
            /* This is timeout case (QL_GENERAL_ERROR) - reset error counter as it's normal behavior */
            /* Only reduce error counter if it's above 0, and do it gradually */
            if (consecutiveErrors > 0)
            {
                consecutiveErrors--;  // Slowly reduce error counter when we have normal timeouts
            }
        }
        /* else: timeout (ret == QL_GENERAL_ERROR) is normal when no data is available, just continue */
        
        /* Additional safety check to prevent infinite loop - check if s_PppRunning is still valid */
        if (!s_PppRunning)
        {
            PRINTF("[PPP] Task: s_PppRunning is false, exiting loop (safety check)\r\n");
            break;
        }
    }

    PRINTF("[PPP] RX task stopped\r\n");
    s_PppRxTaskHandle = NULL;
}

/*!
 * @brief Initialize PPP module.
 */
bool Modem_PPP_Init(void)
{
    if (s_PppInitialized)
    {
        return true;
    }

    memset(&s_PppConfig, 0, sizeof(s_PppConfig));
    s_PppState = kPppState_Idle;
    s_StatusCallback = NULL;
    s_CallbackParam = NULL;
    s_PppPcb = NULL;
    s_PppRunning = false;
    s_PppTxPending = false;
    s_PppRxPending = false;
    s_PppRxPaused = false;
    s_PppRxNeedsStallClear = false;
    s_PppRxNeedsRetry = false;

    /* Create TX semaphore */
    if (ql_os_semaphore_create(&s_PppTxSemaphore, 1, 0) != QL_RET_OK)
    {
        PRINTF("[PPP] Error: Failed to create TX semaphore\r\n");
        return false;
    }

    /* Create USB mutex for serializing TX/RX operations */
    if (ql_os_mutex_create(&s_PppUsbMutex) != QL_RET_OK)
    {
        PRINTF("[PPP] Error: Failed to create USB mutex\r\n");
        return false;
    }

    /* Create RX queue - sends packet index (not pointer) */
    if (ql_os_queue_create(&s_PppRxQueue, sizeof(uint8_t), PPP_RX_QUEUE_SIZE) != QL_RET_OK)
    {
        PRINTF("[PPP] Error: Failed to create RX queue\r\n");
        return false;
    }

    /* Validate that queue was created properly */
    if (s_PppRxQueue == NULL)
    {
        PRINTF("[PPP] Error: RX queue handle is NULL after creation\r\n");
        return false;
    }

    /* Initialize RX packet pool */
    for (int i = 0; i < PPP_RX_QUEUE_SIZE; i++)
    {
        s_PppRxPacketPool[i].length = 0;
    }

    /* Initialize PPP frame reassembly buffer */
    s_PppFrameBufferLen = 0;

    s_PppInitialized = true;
    PRINTF("[PPP] Module initialized\r\n");

    return true;}

/*!
 * @brief Set PPP configuration.
 */
bool Modem_PPP_SetConfig(const ppp_config_t *config)
{
    if (config == NULL)
    {
        return false;
    }

    memcpy(&s_PppConfig, config, sizeof(ppp_config_t));
    
    /* Handle special APN formats like "-ctnet" or "-CTNET" */
    if (s_PppConfig.apn[0] == '-' && strlen(s_PppConfig.apn) > 1)
    {
        /* For formats like "-ctnet" or "-CTNET", use just the part after the dash */
        const char *apn_suffix = s_PppConfig.apn + 1;  /* Skip the "-" */
        PRINTF("[PPP] Config: Raw APN='%s', Using APN='%s', Auth=%d\r\n", 
               config->apn, apn_suffix, s_PppConfig.authType);
        strncpy(s_PppConfig.apn, apn_suffix, sizeof(s_PppConfig.apn) - 1);
        s_PppConfig.apn[sizeof(s_PppConfig.apn) - 1] = '\0';  /* Ensure null termination */
    }
    else
    {
        PRINTF("[PPP] Config: APN=%s, Auth=%d\r\n", s_PppConfig.apn, s_PppConfig.authType);
    }

    return true;
}

/*!
 * @brief Start PPP connection.
 */
bool Modem_PPP_Connect(ppp_status_callback_t callback, void *param)
{
    if (!s_PppInitialized)
    {
        PRINTF("[PPP] Error: Not initialized\r\n");
        return false;
    }

    if (s_PppState != kPppState_Idle)
    {
        PRINTF("[PPP] Error: Already in progress (state=%d)\r\n", s_PppState);
        return false;
    }

    /* Check if PPP interface is ready */
    if (!Modem_Manager_IsDeviceReady())
    {
        PRINTF("[PPP] Error: Modem device not ready\r\n");
        return false;
    }

    s_StatusCallback = callback;
    s_CallbackParam = param;
    s_PppState = kPppState_Dialing;

    /* Set default max retries if not configured */
    if (s_PppConfig.maxRetries == 0)
    {
        s_PppConfig.maxRetries = 5;
    }

    /* Step 0: Check SIM card status */
    PRINTF("[PPP] Checking SIM card status...\r\n");
    char cpinResp[64];
    modem_at_result_t atResult = Modem_AT_SendCommand("AT+CPIN?", cpinResp, sizeof(cpinResp), 5000);
    if (atResult != kModemAt_Ok || strstr(cpinResp, "READY") == NULL)
    {
        PRINTF("[PPP] Error: SIM card not ready\r\n");
        s_PppState = kPppState_Error;
        return false;
    }
    PRINTF("[PPP] SIM card ready\r\n");

    /* Step 1: Check PS network registration status */
    PRINTF("[PPP] Checking PS network registration...\r\n");
    char cgregResp[64];
    atResult = Modem_AT_SendCommand("AT+CGREG?", cgregResp, sizeof(cgregResp), 5000);
    if (atResult != kModemAt_Ok)
    {
        PRINTF("[PPP] Error: Failed to query network status\r\n");
        s_PppState = kPppState_Error;
        return false;
    }

    int stat = 0;
    if (sscanf(cgregResp, "+CGREG: %*d,%d", &stat) == 1 || sscanf(cgregResp, "+CGREG: %d", &stat) == 1)
    {
        if (stat != 1 && stat != 5)
        {
            PRINTF("[PPP] Error: PS network not registered (stat=%d)\r\n", stat);
            s_PppState = kPppState_Error;
            return false;
        }
    }
    PRINTF("[PPP] PS network registered\r\n");

    /* Step 2: Configure PDP context before dial
     * Note: We do NOT stop the AT module (Interface 3) because:
     * - Interface 3 is used for AT configuration and status queries
     * - Interface 3 (PPP interface) will be used for dialing
     * - The two interfaces are independent
     */
    /* AT+CGDCONT=1,"IP","<APN>" - Define PDP context */
    PRINTF("[PPP] Configuring PDP context...\r\n");
    
    /* Build PDP context command with APN if configured */
    char pdpCmd[64];
    if (s_PppConfig.apn[0] != '\0')
    {
        snprintf(pdpCmd, sizeof(pdpCmd), "AT+CGDCONT=1,\"IP\",\"%s\"", s_PppConfig.apn);
    }
    else
    {
        /* Use empty APN - modem will use default */
        snprintf(pdpCmd, sizeof(pdpCmd), "AT+CGDCONT=1,\"IP\",\"\"");
    }
    
    atResult = Modem_AT_SendCommand(pdpCmd, NULL, 0, 5000);
    if (atResult != kModemAt_Ok)
    {
        PRINTF("[PPP] Warning: PDP context config failed: %d\r\n", atResult);
        
        /* Check if PDP context is already activated */
        char cgactResp[128];
        atResult = Modem_AT_SendCommand("AT+CGACT?", cgactResp, sizeof(cgactResp), 5000);
        if (atResult == kModemAt_Ok)
        {
            PRINTF("[PPP] Current PDP context status: %s\r\n", cgactResp);
            /* Check if CID=1 is activated */
            if (strstr(cgactResp, "1,1") == NULL)
            {
                PRINTF("[PPP] Error: PDP context CID=1 not activated\r\n");
                s_PppState = kPppState_Error;
                return false;
            }
        }
        else
        {
            PRINTF("[PPP] Error: PDP context not activated\r\n");
            s_PppState = kPppState_Error;
            return false;
        }
    }
    else
    {
        PRINTF("[PPP] PDP context configured\r\n");
    }

    /* Note: AT+CGACT=1,1 is NOT required - PDP context is automatically activated
     * by ATD*99# when PPP connection is established. This follows Quectel's
     * recommended PPP setting flow in the application note.
     */

    /* Wait after PDP config */
    ql_os_task_sleep_ms(200);

    /* Step 3: Disable echo on PPP interface before dial
     * This prevents the modem from echoing PPP frames, which causes FCS errors
     */
    PRINTF("[PPP] Disabling echo on PPP interface...\r\n");
    atResult = PPP_AT_SendCommand("ATE0", NULL, 0, 3000);
    if (atResult != kModemAt_Ok)
    {
        PRINTF("[PPP] Warning: ATE0 command failed: %d (continuing anyway)\r\n", atResult);
    }
    else
    {
        PRINTF("[PPP] Echo disabled on PPP interface\r\n");
    }

    /* Wait for echo disable to take effect */
    ql_os_task_sleep_ms(200);

    /* Step 4: Send dial command via PPP interface with retry mechanism
     * IMPORTANT: According to Quectel PPP Application Note V1.2:
     * - PPP interface operates in command mode before ATD*99#
     * - After ATD*99# returns CONNECT, it automatically switches to data mode
     */
    uint8_t retryCount = 0;
    bool dialSuccess = false;

    while (retryCount < s_PppConfig.maxRetries)
    {
        PRINTF("[PPP] Dialing %s on PPP interface... (attempt %d/%d)\r\n",
               PPP_DIAL_COMMAND, retryCount + 1, s_PppConfig.maxRetries);

        /* Send dial command via Interface 3 (PPP interface) in command mode */
        atResult = PPP_AT_SendCommand(PPP_DIAL_COMMAND, NULL, 0, 15000);

        if (atResult == kModemAt_Ok)
        {
            dialSuccess = true;
            break;
        }
        else
        {
            PRINTF("[PPP] Dial failed: %d\r\n", atResult);
            retryCount++;
            
            if (retryCount < s_PppConfig.maxRetries)
            {
                PRINTF("[PPP] Waiting 5 seconds before retry...\r\n");
                ql_os_task_sleep_ms(5000);
            }
        }
    }

    if (!dialSuccess)
    {
        PRINTF("[PPP] Error: Max retries (%d) reached, dial failed\r\n", s_PppConfig.maxRetries);
        s_PppState = kPppState_Error;
        return false;
    }

    PRINTF("[PPP] Dial successful, modem entering PPP mode on Interface 3\r\n");
    s_PppState = kPppState_Connecting;
    
    /* Step 5: Wait for modem to fully enter PPP mode
     * This is critical! The modem needs time to:
     * - Close the AT command session on Interface 4
     * - Reconfigure the interface for PPP data mode
     * - Start sending PPP frames
     * According to Quectel documentation, this switch happens automatically
     * after CONNECT response is received.
     * 
     * Increased delay from 2s to 4s to ensure modem is ready for PPP data.
     */
    PRINTF("[PPP] Waiting for modem to enter PPP mode (4 seconds)...\r\n");
    ql_os_task_sleep_ms(4000);
    
    /* Step 5.5: Flush USB receive buffer to clear any remaining echo data
     * This is CRITICAL to prevent echo from interfering with PPP negotiation.
     * We read and discard any data that might be in the USB buffer.
     */
    PRINTF("[PPP] Flushing USB receive buffer...\r\n");
    uint8_t flushBuffer[64];
    usb_status_t flushStatus;
    int flushCount = 0;
    const int MAX_FLUSH_ATTEMPTS = 20;  /* Increased from 10 to ensure complete flush */
    
    while (flushCount < MAX_FLUSH_ATTEMPTS)
    {
        flushStatus = Modem_Manager_Recv(flushBuffer, sizeof(flushBuffer), 
                                         ModemPPP_RxCallback, NULL);
        if (flushStatus != kStatus_USB_Success)
        {
            /* No more data in buffer */
            break;
        }
        
        /* Wait a bit for the callback */
        ql_os_task_sleep_ms(50);  /* Reduced wait time */
        flushCount++;
    }
    
    if (flushCount > 0)
    {
        PRINTF("[PPP] Flushed %d packets from USB buffer\r\n", flushCount);
    }
    else
    {
        PRINTF("[PPP] USB buffer is clean\r\n");
    }
    
    /* Additional delay to ensure all echo data is cleared and modem is ready */
    ql_os_task_sleep_ms(1000);
    
    /* Reset PPP frame reassembly buffer before starting PPP negotiation
     * This ensures we start with a clean state
     */
    s_PppFrameBufferLen = 0;
    
    /* Step 6: Create PPP interface */
    s_PppPcb = pppos_create(&s_PppNetif, ModemPPP_OutputCallback,
                            ModemPPP_StatusCallback, NULL);

    if (s_PppPcb == NULL)
    {
        PRINTF("[PPP] Error: Failed to create PPP interface\r\n");
        s_PppState = kPppState_Error;
        return false;
    }

    PRINTF("[PPP] PPP interface created\r\n");

    /* Set phase notification callback to track PPP negotiation */
#if PPP_NOTIFY_PHASE
    ppp_set_notify_phase_callback(s_PppPcb, ModemPPP_PhaseCallback);
    PRINTF("[PPP] Phase notification callback registered\r\n");
#endif

    /* Configure PPP options for USB transport
     * 
     * IMPORTANT: Disable PFC (Protocol Field Compression) and ACFC 
     * (Address/Control Field Compression) for better compatibility.
     * Some modems have issues with these options.
     * 
     * We also disable ACCM negotiation initially to use default behavior,
     * then let LCP negotiate the appropriate settings.
     */
    
    /* Disable PFC and ACFC for compatibility */
    s_PppPcb->lcp_wantoptions.neg_pcompression = 0;
    s_PppPcb->lcp_wantoptions.neg_accompression = 0;
    s_PppPcb->lcp_allowoptions.neg_pcompression = 0;
    s_PppPcb->lcp_allowoptions.neg_accompression = 0;
    
    PRINTF("[PPP] PFC and ACFC disabled for compatibility\r\n");
    
    /* Configure ACCM - use default 0xFFFFFFFF for now, let LCP negotiate 
     * This is safer than forcing ACCM=0 which some modems may not support
     */
    ppp_set_neg_asyncmap(s_PppPcb, 1);  /* Enable ACCM negotiation */
    ppp_set_asyncmap(s_PppPcb, 0x00000000);  /* Request ACCM=0 for USB */
    
    PRINTF("[PPP] ACCM negotiation enabled, requesting 0x00000000\r\n");

    /* Set authentication if configured */
    if (s_PppConfig.authType == 1) /* PAP */
    {
        ppp_set_auth(s_PppPcb, PPPAUTHTYPE_PAP,
                    s_PppConfig.username, s_PppConfig.password);
        PRINTF("[PPP] PAP authentication configured\r\n");
    }
    else if (s_PppConfig.authType == 2) /* CHAP */
    {
        ppp_set_auth(s_PppPcb, PPPAUTHTYPE_CHAP,
                    s_PppConfig.username, s_PppConfig.password);
        PRINTF("[PPP] CHAP authentication configured\r\n");
    }
    else
    {
        /* Default: Use PAP with empty username/password
         * Many modems require authentication even if the operator doesn't
         * Using empty credentials is often accepted
         */
        ppp_set_auth(s_PppPcb, PPPAUTHTYPE_PAP, "", "");
        PRINTF("[PPP] Default PAP authentication (empty credentials) configured\r\n");
    }

    /* Ask for DNS servers */
#if LWIP_DNS
    ppp_set_usepeerdns(s_PppPcb, 1);
#endif

    /* Start PPP running flag */
    s_PppRunning = true;

    /* Step 7: Start RX task BEFORE ppp_connect
     * This is CRITICAL! RX must be pending before any TX happens.
     * If RX starts after TX, it may get cancelled by some USB stack behavior.
     * Interface 3 is now in data mode after CONNECT response.
     */
    if (ql_os_task_create(&s_PppRxTaskHandle, PPP_RX_TASK_STACK_SIZE, PPP_RX_TASK_PRIORITY,
                          "ppp_rx", ModemPPP_RxTask, NULL) != QL_RET_OK)
    {
        PRINTF("[PPP] Error: Failed to create RX task\r\n");
        s_PppRunning = false;
        s_PppState = kPppState_Error;
        return false;
    }
    
    /* Small delay to let RX task start and submit its first receive request */
    ql_os_task_sleep_ms(100);

    /* Step 8: Start PPP connection - this will trigger TX (LCP packets)
     * RX is already pending on Interface 3, so TX and RX can run concurrently
     * Interface 3 is now in data mode, so all data will be treated as PPP frames
     */
    err_t err = ppp_connect(s_PppPcb, 0);
    if (err != ERR_OK)
    {
        PRINTF("[PPP] Error: ppp_connect failed (%d)\r\n", err);
        s_PppRunning = false;
        s_PppState = kPppState_Error;
        return false;
    }

    PRINTF("[PPP] Waiting for connection...\r\n");
    return true;
}

/*!
 * @brief Disconnect PPP connection.
 */
bool Modem_PPP_Disconnect(void)
{
    if (s_PppState == kPppState_Idle)
    {
        return true;
    }

    PRINTF("[PPP] Disconnecting...\r\n");
    s_PppRunning = false;
    s_PppState = kPppState_Disconnecting;

    /* Method 1: Send LCP Terminate-Request (PPP standard method)
     * This is the recommended way according to PPP Application Note
     */
    if (s_PppPcb != NULL)
    {
        PRINTF("[PPP] Sending LCP Terminate-Request...\r\n");
        ppp_close(s_PppPcb, 0);
        s_PppPcb = NULL;
    }

    /* Wait for RX task to stop */
    int timeout = 20;
    while (s_PppRxTaskHandle != NULL && timeout-- > 0)
    {
        ql_os_task_sleep_ms(100);
    }

    /* Wait a bit for modem to process the disconnect */
    ql_os_task_sleep_ms(1000);

    /* Method 2: Optional - Use AT+QPPPDROP for graceful termination
     * Note: This command should be sent via AT interface after PPP is closed
     * This is optional as ppp_close() already sends proper termination
     * 
     * To use AT+QPPPDROP:
     * 1. The AT interface must be available
     * 2. Command: AT+QPPPDROP=1 (send TERM REQ and hang up)
     * 
     * Example (commented out - enable if needed):
     * Modem_AT_SendCommand("AT+QPPPDROP=1", NULL, 0, 5000);
     */

    s_PppState = kPppState_Idle;
    PRINTF("[PPP] Disconnected\r\n");

    return true;
}

/*!
 * @brief Get current PPP state.
 */
ppp_state_t Modem_PPP_GetState(void)
{
    return s_PppState;
}

/*!
 * @brief Check if PPP is connected.
 */
bool Modem_PPP_IsConnected(void)
{
    return s_PppState == kPppState_Connected;
}

/*!
 * @brief Get PPP network interface.
 */
struct netif *Modem_PPP_GetNetif(void)
{
    if (s_PppState == kPppState_Connected)
    {
        return &s_PppNetif;
    }
    return NULL;
}

/*!
 * @brief Process PPP events.
 */
void Modem_PPP_Process(void)
{
    /* PPP processing is handled by LwIP tcpip thread and RX task */
    /* This function can be used for additional state management if needed */
}

/*!
 * @brief Get local IP address.
 */
bool Modem_PPP_GetLocalIP(char *ipBuf, uint16_t size)
{
    if (ipBuf == NULL || size == 0 || s_PppState != kPppState_Connected)
    {
        return false;
    }

#if LWIP_IPV4
    const ip4_addr_t *ip = netif_ip4_addr(&s_PppNetif);
    snprintf(ipBuf, size, "%s", ip4addr_ntoa(ip));
    return true;
#else
    return false;
#endif
}

/*!
 * @brief Get gateway IP address.
 */
bool Modem_PPP_GetGatewayIP(char *ipBuf, uint16_t size)
{
    if (ipBuf == NULL || size == 0 || s_PppState != kPppState_Connected)
    {
        return false;
    }

#if LWIP_IPV4
    const ip4_addr_t *ip = netif_ip4_gw(&s_PppNetif);
    snprintf(ipBuf, size, "%s", ip4addr_ntoa(ip));
    return true;
#else
    return false;
#endif
}

/*!
 * @brief Get DNS server IP addresses.
 */
bool Modem_PPP_GetDNS(char *dns1Buf, char *dns2Buf, uint16_t size)
{
    if (s_PppState != kPppState_Connected)
    {
        return false;
    }

#if LWIP_DNS
    const ip_addr_t *dns1 = dns_getserver(0);
    const ip_addr_t *dns2 = dns_getserver(1);

    if (dns1Buf != NULL && size > 0)
    {
        snprintf(dns1Buf, size, "%s", ipaddr_ntoa(dns1));
    }

    if (dns2Buf != NULL && size > 0)
    {
        snprintf(dns2Buf, size, "%s", ipaddr_ntoa(dns2));
    }

    return true;
#else
    return false;
#endif
}