/*
 * Copyright 2025 NXP
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modem_at.h"
#include "modem_manager.h"
#include "log_manager.h"
#include "../usb_host/usb_host_vendorspecific.h"
#include "fsl_debug_console.h"
#include "ql_os.h"
#include <string.h>

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*! @brief AT command prefix */
#define AT_PREFIX       "AT"

/*! @brief AT command terminator */
#define AT_TERMINATOR   "\r"

/*! @brief AT response OK */
#define AT_RESPONSE_OK      "OK"

/*! @brief AT response ERROR */
#define AT_RESPONSE_ERROR   "ERROR"

/*! @brief AT response CME ERROR */
#define AT_RESPONSE_CME_ERROR   "+CME ERROR"

/*! @brief AT response CMS ERROR */
#define AT_RESPONSE_CMS_ERROR   "+CMS ERROR"

/*! @brief AT response CONNECT */
#define AT_RESPONSE_CONNECT    "CONNECT"

/*! @brief AT receive buffer size */
#define AT_RX_BUF_SIZE         512

/*! @brief AT send buffer size */
#define AT_TX_BUF_SIZE         256

/*******************************************************************************
 * Variables
 ******************************************************************************/

static bool s_AtInitialized = false;
static char s_ResponseBuffer[MODEM_AT_RESPONSE_BUF_SIZE];
static uint16_t s_ResponseLen = 0;

/* Async receive buffer and state */
static uint8_t s_RxBuffer[AT_RX_BUF_SIZE];
static volatile uint16_t s_RxLen = 0;
static volatile bool s_RxDone = false;
static volatile bool s_RxPending = false;  /* Track if RX is in progress */

/* Sync transfer state */
static volatile bool s_TxDone = false;
static volatile usb_status_t s_TxStatus = kStatus_USB_Error;

/* Semaphore for blocking AT command */
static ql_sem_t s_AtSemaphore = NULL;

/* Current AT command state */
static volatile bool s_WaitingResponse = false;
static modem_at_callback_t s_AsyncCallback = NULL;
static void *s_AsyncCallbackParam = NULL;

/* Cancel state tracking */
static volatile bool s_CancelInProgress = false;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

static void Modem_AT_TxCallback(void *param, uint8_t *buffer, uint32_t length, usb_status_t status);
static void Modem_AT_RxCallback(void *param, uint8_t *buffer, uint32_t length, usb_status_t status);
static modem_at_result_t Modem_AT_ParseResponse(const char *response, uint16_t len);
static void Modem_AT_StartRecv(void);

/*******************************************************************************
 * Code
 ******************************************************************************/

/*!
 * @brief USB transmit callback.
 */
static void Modem_AT_TxCallback(void *param, uint8_t *buffer, uint32_t length, usb_status_t status)
{
    s_TxDone = true;
    s_TxStatus = status;
    
    LOGD_AT("TX Callback: len=%d, status=0x%X\r\n", length, status);
    
    if (s_AtSemaphore != NULL)
    {
        ql_os_semaphore_release(s_AtSemaphore);
    }
}

/*!
 * @brief USB receive callback.
 */
static void Modem_AT_RxCallback(void *param, uint8_t *buffer, uint32_t length, usb_status_t status)
{
    LOGD_AT("RxCallback ENTER: status=0x%X, len=%d, s_RxPending=%d, s_CancelInProgress=%d\r\n",
               status, length, s_RxPending, s_CancelInProgress);    
    s_RxPending = false;  /* RX no longer pending */
    
    /* If cancel in progress, just mark it done and don't process */
    if (s_CancelInProgress)
    {
        PRINTF("[AT] RxCallback: Cancel was in progress, ignoring\r\n");
        s_CancelInProgress = false;
        return;
    }
    
    if (status == kStatus_USB_Success && length > 0)
    {
        /* Append to response buffer */
        if (s_ResponseLen + length < MODEM_AT_RESPONSE_BUF_SIZE - 1)
        {
            memcpy(&s_ResponseBuffer[s_ResponseLen], buffer, length);
            s_ResponseLen += length;
            s_ResponseBuffer[s_ResponseLen] = '\0';
            
            LOGD_AT("RX: %.*s\r\n", length, buffer);
        }
        
        /* Check if we have a complete response (ends with OK, ERROR, or CONNECT) */
        if (strstr(s_ResponseBuffer, "\r\nOK\r\n") != NULL ||
            strstr(s_ResponseBuffer, "\r\nERROR\r\n") != NULL ||
            strstr(s_ResponseBuffer, "\r\n+CME ERROR:") != NULL ||
            strstr(s_ResponseBuffer, "\r\n+CMS ERROR:") != NULL ||
            strstr(s_ResponseBuffer, "\r\nCONNECT") != NULL)
        {
            s_RxDone = true;
            
            if (s_AtSemaphore != NULL)
            {
                ql_os_semaphore_release(s_AtSemaphore);
            }
        }
        else if (s_WaitingResponse)
        {
            /* Continue receiving */
            Modem_AT_StartRecv();
        }
    }
    else
    {
        PRINTF("[AT] RX Callback: status=0x%X, len=%d\r\n", status, length);
        
        /* Restart receive on error if still waiting */
        if (s_WaitingResponse && status != kStatus_USB_TransferCancel)
        {
            Modem_AT_StartRecv();
        }
    }
}

/*!
 * @brief Start asynchronous receive.
 */
static void Modem_AT_StartRecv(void)
{
    usb_status_t status;
    
    /* Don't start if already pending */
    if (s_RxPending)
    {
        PRINTF("[AT] StartRecv: already pending, skip\r\n");
        return;
    }
    
    PRINTF("[AT] StartRecv: calling Modem_Manager_AT_Recv...\r\n");
    status = Modem_Manager_AT_Recv(s_RxBuffer, AT_RX_BUF_SIZE, 
                                    Modem_AT_RxCallback, NULL);
    PRINTF("[AT] StartRecv: status=0x%X\r\n", status);
    if (status == kStatus_USB_Success)
    {
        s_RxPending = true;
        PRINTF("[AT] StartRecv: RX pending set to true\r\n");
    }
    else
    {
        PRINTF("[AT] StartRecv: FAILED to start RX!\r\n");
    }
}

/*!
 * @brief Parse AT command response.
 */
static modem_at_result_t Modem_AT_ParseResponse(const char *response, uint16_t len)
{
    if (response == NULL || len == 0)
    {
        return kModemAt_NoResponse;
    }
    
    /* Check for OK */
    if (strstr(response, "\r\nOK\r\n") != NULL)
    {
        return kModemAt_Ok;
    }
    
    /* Check for ERROR */
    if (strstr(response, "\r\nERROR\r\n") != NULL)
    {
        return kModemAt_Error;
    }
    
    /* Check for CME ERROR */
    if (strstr(response, "+CME ERROR:") != NULL)
    {
        return kModemAt_CmeError;
    }
    
    /* Check for CMS ERROR */
    if (strstr(response, "+CMS ERROR:") != NULL)
    {
        return kModemAt_CmsError;
    }
    
    /* Check for CONNECT (PPP mode) */
    if (strstr(response, "CONNECT") != NULL)
    {
        return kModemAt_Ok;
    }
    
    return kModemAt_NoResponse;
}

/*!
 * @brief Initialize AT command module.
 */
bool Modem_AT_Init(void)
{
    if (s_AtInitialized)
    {
        return true;
    }

    /* Create semaphore for blocking AT commands */
    if (ql_os_semaphore_create(&s_AtSemaphore, 1, 0) != QL_RET_OK)
    {
        PRINTF("[AT] ERROR: Failed to create semaphore\r\n");
        return false;
    }

    s_AtInitialized = true;
    s_WaitingResponse = false;
    memset(s_ResponseBuffer, 0, sizeof(s_ResponseBuffer));
    s_ResponseLen = 0;

    PRINTF("[AT] Module initialized\r\n");
    return true;
}

/*!
 * @brief Stop any pending AT RX operation.
 * This should be called before starting PPP to prevent interference with PPP.
 * 
 * IMPORTANT: This function MUST cancel any pending USB transfer to ensure
 * the AT interface is completely idle before PPP starts. While EHCI stops
 * all bulk transfers during cancel, this is acceptable because:
 * 1. This function is called BEFORE PPP RX starts
 * 2. After cancel, the EHCI schedule will be clean and ready for PPP
 * 
 * @param forceCancel If true, force cancel even if RX doesn't seem pending
 *                    (used when switching to PPP mode)
 */
void Modem_AT_Stop(void)
{
    PRINTF("[AT] Stopping AT module...\r\n");
    
    /* Mark that we're no longer waiting for response */
    s_WaitingResponse = false;
    
    /* Check if RX is pending at software level */
    if (s_RxPending)
    {
        PRINTF("[AT] RX is pending, cancelling USB transfer...\r\n");
        
        /* Set cancel flag so callback knows to ignore the result */
        s_CancelInProgress = true;
        
        /* Cancel the USB transfer
         * NOTE: This will stop EHCI async schedule temporarily,
         * but it will be restarted automatically by the driver.
         * This is necessary to ensure AT interface is completely idle.
         */
        usb_status_t status = Modem_Manager_AT_Cancel();
        PRINTF("[AT] USB cancel returned 0x%X\r\n", status);
        
        /* Wait for cancel callback to complete */
        int waitCount = 0;
        while (s_CancelInProgress && waitCount < 50)
        {
            ql_os_task_sleep_ms(10);
            waitCount++;
        }
        
        if (s_CancelInProgress)
        {
            PRINTF("[AT] WARNING: Cancel callback not received after %d ms\r\n", waitCount * 10);
            s_CancelInProgress = false;
        }
        else
        {
            PRINTF("[AT] Cancel completed (waited %d ms)\r\n", waitCount * 10);
        }
        
        s_RxPending = false;
    }
    else
    {
        PRINTF("[AT] No RX pending at software level\r\n");
        
        /* Even if software thinks RX is not pending, the USB hardware
         * might still have a transfer in progress. We need to cancel
         * to ensure the AT endpoint is truly idle.
         * 
         * This is important for PPP transition: the modem may have
         * already sent data on the PPP endpoint while we're still
         * waiting on the AT endpoint.
         */
        PRINTF("[AT] Force cancelling AT USB transfer to ensure idle state...\r\n");
        s_CancelInProgress = true;
        usb_status_t status = Modem_Manager_AT_Cancel();
        PRINTF("[AT] Force cancel returned 0x%X\r\n", status);
        
        /* Brief wait for any in-progress callback */
        ql_os_task_sleep_ms(50);
        s_CancelInProgress = false;
    }
    
    /* Clear state */
    memset(s_ResponseBuffer, 0, sizeof(s_ResponseBuffer));
    s_ResponseLen = 0;
    s_RxDone = false;
    s_RxPending = false;
    
    PRINTF("[AT] AT module stopped\r\n");
}

/*!
 * @brief Send AT command and wait for response (blocking).
 */
modem_at_result_t Modem_AT_SendCommand(const char *command, char *response, uint16_t responseSize, uint32_t timeoutMs)
{
    char atCmd[AT_TX_BUF_SIZE];
    uint16_t cmdLen;
    usb_status_t status;
    modem_at_result_t result = kModemAt_Error;
    uint32_t startTime;
    
    if (!s_AtInitialized)
    {
        PRINTF("[AT] Error: Module not initialized\r\n");
        return kModemAt_InvalidParam;
    }
    
    if (!Modem_Manager_IsATReady())
    {
        PRINTF("[AT] Error: AT interface not ready\r\n");
        return kModemAt_InvalidParam;
    }

    /* Build AT command */
    if (strncmp(command, "AT", 2) == 0)
    {
        /* Command already has AT prefix */
        snprintf(atCmd, sizeof(atCmd), "%s%s", command, AT_TERMINATOR);
    }
    else
    {
        /* Add AT prefix */
        snprintf(atCmd, sizeof(atCmd), "%s%s%s", AT_PREFIX, command, AT_TERMINATOR);
    }
    cmdLen = (uint16_t)strlen(atCmd);

    PRINTF("[AT] >> %s", atCmd);

    /* Cancel any pending RX from previous command */
    if (s_RxPending)
    {
        PRINTF("[AT] Cancelling previous RX...\r\n");
        s_CancelInProgress = true;
        Modem_Manager_AT_Cancel();
        
        /* Wait for cancel callback to complete */
        int waitCount = 0;
        while (s_CancelInProgress && waitCount < 50)
        {
            ql_os_task_sleep_ms(10);
            waitCount++;
        }
        PRINTF("[AT] Cancel wait complete (waited %d ms)\r\n", waitCount * 10);
        s_RxPending = false;
    }

    /* Reset state */
    memset(s_ResponseBuffer, 0, sizeof(s_ResponseBuffer));
    s_ResponseLen = 0;
    s_RxDone = false;
    s_RxPending = false;
    s_TxDone = false;
    s_WaitingResponse = true;
    s_CancelInProgress = false;  /* Ensure this is cleared */

    /* Start receiving first */
    Modem_AT_StartRecv();
    
    /* Small delay for USB to be ready */
    ql_os_task_sleep_ms(10);

    /* Send command */
    status = Modem_Manager_AT_Send((uint8_t *)atCmd, cmdLen, 
                                    Modem_AT_TxCallback, NULL);
    if (status != kStatus_USB_Success)
    {
        PRINTF("[AT] ERROR: Send failed (0x%X)\r\n", status);
        s_WaitingResponse = false;
        return kModemAt_Error;
    }

    /* Wait for response with timeout */
    startTime = ql_os_uptime_ms();
    while (!s_RxDone)
    {
        if (ql_os_semaphore_wait(s_AtSemaphore, 100) != QL_RET_OK)
        {
            /* Check timeout */
            if ((ql_os_uptime_ms() - startTime) >= timeoutMs)
            {
                PRINTF("[AT] TIMEOUT after %d ms\r\n", timeoutMs);
                s_WaitingResponse = false;
                s_RxPending = false;  /* Clear pending state on timeout */
                return kModemAt_Timeout;
            }
        }
    }

    s_WaitingResponse = false;
    
    /* Parse response */
    result = Modem_AT_ParseResponse(s_ResponseBuffer, s_ResponseLen);
    
    /* Copy response to caller's buffer */
    if (response != NULL && responseSize > 0)
    {
        strncpy(response, s_ResponseBuffer, responseSize - 1);
        response[responseSize - 1] = '\0';
    }
    
    PRINTF("[AT] << %s\r\n", s_ResponseBuffer);
    PRINTF("[AT] Result: %d\r\n", result);

    return result;
}

/*!
 * @brief Send AT command with callback (non-blocking).
 */
bool Modem_AT_SendCommandAsync(const char *command, modem_at_callback_t callback, void *param, uint32_t timeoutMs)
{
    /* TODO: Implement async AT command handling */
    (void)command;
    (void)callback;
    (void)param;
    (void)timeoutMs;

    return false;
}

/*!
 * @brief Check if modem is ready for AT commands.
 */
bool Modem_AT_IsReady(void)
{
    return s_AtInitialized && !s_WaitingResponse && Modem_Manager_IsATReady();
}

/*!
 * @brief Process pending AT command responses.
 */
void Modem_AT_Process(void)
{
    /* Currently handled by callbacks */
}

/*!
 * @brief Send AT and check response.
 */
bool Modem_AT_Test(void)
{
    char response[64];
    modem_at_result_t result;
    
    result = Modem_AT_SendCommand("", response, sizeof(response), MODEM_AT_DEFAULT_TIMEOUT_MS);
    
    return (result == kModemAt_Ok);
}

/*!
 * @brief Check SIM card status (AT+CPIN?).
 */
bool Modem_AT_CheckSIM(char *status, uint16_t size)
{
    modem_at_result_t result;

    if (status == NULL || size == 0)
    {
        return false;
    }

    result = Modem_AT_SendCommand("+CPIN?", status, size, MODEM_AT_DEFAULT_TIMEOUT_MS);

    if (result == kModemAt_Ok)
    {
        /* Check for READY response */
        if (strstr(status, "READY") != NULL)
        {
            return true;
        }
    }

    return false;
}

/*!
 * @brief Check network registration (AT+CREG?).
 */
modem_at_result_t Modem_AT_CheckNetworkReg(char *stat, uint16_t size)
{
    if (stat == NULL || size == 0)
    {
        return kModemAt_InvalidParam;
    }

    return Modem_AT_SendCommand("+CREG?", stat, size, MODEM_AT_DEFAULT_TIMEOUT_MS);
}

/*!
 * @brief Check signal quality (AT+CSQ).
 */
modem_at_result_t Modem_AT_GetSignalQuality(char *rssi, char *ber, uint16_t size)
{
    char response[128];
    modem_at_result_t result;
    char *pStart, *pEnd;

    if (rssi == NULL || ber == NULL || size == 0)
    {
        return kModemAt_InvalidParam;
    }

    result = Modem_AT_SendCommand("+CSQ", response, sizeof(response), MODEM_AT_DEFAULT_TIMEOUT_MS);

    if (result == kModemAt_Ok)
    {
        /* Parse +CSQ: <rssi>,<ber> */
        pStart = strstr(response, "+CSQ:");
        if (pStart != NULL)
        {
            pStart += 5; /* Skip "+CSQ:" */
            while (*pStart == ' ') pStart++; /* Skip spaces */

            /* Extract RSSI */
            pEnd = strchr(pStart, ',');
            if (pEnd != NULL)
            {
                uint16_t len = (uint16_t)(pEnd - pStart);
                if (len < size)
                {
                    strncpy(rssi, pStart, len);
                    rssi[len] = '\0';
                }

                /* Extract BER */
                pStart = pEnd + 1;
                pEnd = strchr(pStart, '\r');
                if (pEnd != NULL)
                {
                    len = (uint16_t)(pEnd - pStart);
                    if (len < size)
                    {
                        strncpy(ber, pStart, len);
                        ber[len] = '\0';
                    }
                }
            }
        }
    }

    return result;
}

/*!
 * @brief Get modem identification (ATI).
 */
modem_at_result_t Modem_AT_GetIdentification(char *info, uint16_t size)
{
    if (info == NULL || size == 0)
    {
        return kModemAt_InvalidParam;
    }

    return Modem_AT_SendCommand("I", info, size, MODEM_AT_DEFAULT_TIMEOUT_MS);
}

/*!
 * @brief Check EPS network registration (AT+CEREG?).
 */
modem_at_result_t Modem_AT_CheckEPSNetworkReg(char *stat, uint16_t size)
{
    if (stat == NULL || size == 0)
    {
        return kModemAt_InvalidParam;
    }

    return Modem_AT_SendCommand("+CEREG?", stat, size, MODEM_AT_DEFAULT_TIMEOUT_MS);
}

/*!
 * @brief Set PDP context (AT+CGDCONT).
 */
modem_at_result_t Modem_AT_SetPDPContext(uint8_t cid, const char *pdpType, const char *apn)
{
    char cmd[128];
    char response[64];
    
    if (pdpType == NULL)
    {
        pdpType = "IP";
    }
    
    if (apn == NULL)
    {
        apn = "";
    }
    
    snprintf(cmd, sizeof(cmd), "+CGDCONT=%d,\"%s\",\"%s\"", cid, pdpType, apn);
    
    return Modem_AT_SendCommand(cmd, response, sizeof(response), MODEM_AT_DEFAULT_TIMEOUT_MS);
}

/*!
 * @brief Dial PPP connection (ATD*99#).
 */
modem_at_result_t Modem_AT_DialPPP(char *response, uint16_t size)
{
    if (response == NULL || size == 0)
    {
        return kModemAt_InvalidParam;
    }

    /* Use longer timeout for dial */
    return Modem_AT_SendCommand("D*99#", response, size, 10000);
}

/*******************************************************************************
 * Stage 2 Test Functions
 ******************************************************************************/

/*!
 * @brief Run Stage 2 AT command tests.
 */
bool Modem_AT_RunTests(modem_at_test_result_t *result)
{
    char response[256];
    char rssiStr[16], berStr[16];
    modem_at_result_t atResult;
    bool allPassed = true;
    
    if (result == NULL)
    {
        return false;
    }
    
    /* Initialize result */
    memset(result, 0, sizeof(modem_at_test_result_t));
    result->totalTests = 5;
    result->rssi = -1;
    result->ber = -1;
    result->networkStat = -1;
    
    PRINTF("\r\n");
    PRINTF("========================================\r\n");
    PRINTF("  Stage 2 AT Command Test Suite\r\n");
    PRINTF("========================================\r\n");
    PRINTF("\r\n");
    
    /* Test 1: AT communication */
    PRINTF("[Test 1/5] AT Communication Test...\r\n");
    result->atTestPassed = Modem_AT_Test();
    if (result->atTestPassed)
    {
        PRINTF("          Result: PASSED\r\n");
        result->totalPassed++;
    }
    else
    {
        PRINTF("          Result: FAILED\r\n");
        allPassed = false;
    }
    ql_os_task_sleep_ms(100);
    
    /* Test 2: Modem identification */
    PRINTF("\r\n[Test 2/5] Modem Identification Test...\r\n");
    atResult = Modem_AT_GetIdentification(response, sizeof(response));
    if (atResult == kModemAt_Ok)
    {
        result->identPassed = true;
        result->totalPassed++;
        strncpy(result->modemIdent, response, sizeof(result->modemIdent) - 1);
        PRINTF("          Modem Info:\r\n");
        PRINTF("          %s\r\n", response);
        PRINTF("          Result: PASSED\r\n");
    }
    else
    {
        PRINTF("          Result: FAILED (error: %d)\r\n", atResult);
        allPassed = false;
    }
    ql_os_task_sleep_ms(100);
    
    /* Test 3: SIM card status */
    PRINTF("\r\n[Test 3/5] SIM Card Status Test...\r\n");
    if (Modem_AT_CheckSIM(response, sizeof(response)))
    {
        result->simTestPassed = true;
        result->totalPassed++;
        strncpy(result->simStatus, "READY", sizeof(result->simStatus) - 1);
        PRINTF("          SIM Status: READY\r\n");
        PRINTF("          Result: PASSED\r\n");
    }
    else
    {
        strncpy(result->simStatus, response, sizeof(result->simStatus) - 1);
        /* Check if it's just not ready yet */
        if (strstr(response, "SIM PIN") != NULL || 
            strstr(response, "SIM PUK") != NULL ||
            strstr(response, "NOT INSERTED") != NULL)
        {
            PRINTF("          SIM Status: %s\r\n", response);
            PRINTF("          Result: FAILED (SIM not ready)\r\n");
        }
        else
        {
            PRINTF("          SIM Status: %s\r\n", response);
            PRINTF("          Result: FAILED\r\n");
        }
        allPassed = false;
    }
    ql_os_task_sleep_ms(100);
    
    /* Test 4: Signal quality */
    PRINTF("\r\n[Test 4/5] Signal Quality Test...\r\n");
    atResult = Modem_AT_GetSignalQuality(rssiStr, berStr, sizeof(rssiStr));
    if (atResult == kModemAt_Ok)
    {
        result->signalTestPassed = true;
        result->totalPassed++;
        result->rssi = atoi(rssiStr);
        result->ber = atoi(berStr);
        
        if (result->rssi == 99)
        {
            PRINTF("          RSSI: Not detectable\r\n");
            PRINTF("          Result: WARNING (no signal)\r\n");
        }
        else
        {
            int dbm = -113 + result->rssi * 2;
            PRINTF("          RSSI: %d (%d dBm)\r\n", result->rssi, dbm);
            PRINTF("          BER:  %d\r\n", result->ber);
            PRINTF("          Result: PASSED\r\n");
        }
    }
    else
    {
        PRINTF("          Result: FAILED (error: %d)\r\n", atResult);
        allPassed = false;
    }
    ql_os_task_sleep_ms(100);
    
    /* Test 5: Network registration */
    PRINTF("\r\n[Test 5/5] Network Registration Test...\r\n");
    atResult = Modem_AT_CheckEPSNetworkReg(response, sizeof(response));
    if (atResult == kModemAt_Ok)
    {
        /* Parse +CEREG: <n>,<stat> - the SECOND parameter is the registration status */
        char *pStat = strstr(response, "+CEREG:");
        if (pStat != NULL)
        {
            pStat += 7;  /* Skip "+CEREG:" */
            while (*pStat == ' ') pStat++;  /* Skip spaces */
            /* Skip first parameter (n value) */
            while (*pStat != ',' && *pStat != '\0' && *pStat != '\r') pStat++;
            if (*pStat == ',') pStat++;  /* Skip comma */
            while (*pStat == ' ') pStat++;  /* Skip spaces after comma */
            result->networkStat = atoi(pStat);  /* Parse second parameter (stat) */
            
            switch (result->networkStat)
            {
                case 1:
                    PRINTF("          Status: Registered (home)\r\n");
                    result->networkRegPassed = true;
                    result->totalPassed++;
                    PRINTF("          Result: PASSED\r\n");
                    break;
                case 5:
                    PRINTF("          Status: Registered (roaming)\r\n");
                    result->networkRegPassed = true;
                    result->totalPassed++;
                    PRINTF("          Result: PASSED\r\n");
                    break;
                case 2:
                    PRINTF("          Status: Searching...\r\n");
                    PRINTF("          Result: FAILED (searching)\r\n");
                    break;
                case 0:
                    PRINTF("          Status: Not registered\r\n");
                    PRINTF("          Result: FAILED (not registered)\r\n");
                    break;
                case 3:
                    PRINTF("          Status: Registration denied\r\n");
                    PRINTF("          Result: FAILED (denied)\r\n");
                    break;
                default:
                    PRINTF("          Status: Unknown (%d)\r\n", result->networkStat);
                    PRINTF("          Result: FAILED\r\n");
                    break;
            }
            
            if (result->networkStat != 1 && result->networkStat != 5)
            {
                allPassed = false;
            }
        }
        else
        {
            PRINTF("          Response: %s\r\n", response);
            PRINTF("          Result: FAILED (parse error)\r\n");
            allPassed = false;
        }
    }
    else
    {
        PRINTF("          Result: FAILED (error: %d)\r\n", atResult);
        allPassed = false;
    }
    
    /* Print summary */
    PRINTF("\r\n");
    PRINTF("========================================\r\n");
    PRINTF("  Test Summary\r\n");
    PRINTF("========================================\r\n");
    PRINTF("  Tests Passed: %d/%d\r\n", result->totalPassed, result->totalTests);
    
    if (allPassed)
    {
        PRINTF("  Overall Result: ALL TESTS PASSED\r\n");
        PRINTF("========================================\r\n");
        PRINTF("\r\n");
        PRINTF("  Stage 2 COMPLETE - Ready for Stage 3\r\n");
    }
    else
    {
        PRINTF("  Overall Result: SOME TESTS FAILED\r\n");
        PRINTF("========================================\r\n");
        PRINTF("\r\n");
        PRINTF("  Please check modem/SIM/network status\r\n");
    }
    PRINTF("\r\n");
    
    return allPassed;
}

/*!
 * @brief Print test results.
 */
void Modem_AT_PrintTestResults(const modem_at_test_result_t *result)
{
    if (result == NULL)
    {
        return;
    }
    
    PRINTF("\r\n");
    PRINTF("========================================\r\n");
    PRINTF("  AT Command Test Results\r\n");
    PRINTF("========================================\r\n");
    PRINTF("  [1] AT Communication:  %s\r\n", result->atTestPassed ? "PASS" : "FAIL");
    PRINTF("  [2] Modem ID:          %s\r\n", result->identPassed ? "PASS" : "FAIL");
    PRINTF("  [3] SIM Card:          %s\r\n", result->simTestPassed ? "PASS" : "FAIL");
    PRINTF("  [4] Signal Quality:    %s\r\n", result->signalTestPassed ? "PASS" : "FAIL");
    PRINTF("  [5] Network Reg:       %s\r\n", result->networkRegPassed ? "PASS" : "FAIL");
    PRINTF("----------------------------------------\r\n");
    PRINTF("  Total: %d/%d tests passed\r\n", result->totalPassed, result->totalTests);
    PRINTF("========================================\r\n");
}