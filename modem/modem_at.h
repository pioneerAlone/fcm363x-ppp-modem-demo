/*
 * Copyright 2025 NXP
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _MODEM_AT_H_
#define _MODEM_AT_H_

#include <stdint.h>
#include <stdbool.h>

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*! @brief AT command response buffer size */
#define MODEM_AT_RESPONSE_BUF_SIZE   512

/*! @brief AT command timeout in milliseconds */
#define MODEM_AT_DEFAULT_TIMEOUT_MS  3000

/*! @brief AT command result codes */
typedef enum _modem_at_result
{
    kModemAt_Ok = 0,          /*!< OK response */
    kModemAt_Error,           /*!< ERROR response */
    kModemAt_Timeout,         /*!< Timeout */
    kModemAt_CmeError,        /*!< +CME ERROR */
    kModemAt_CmsError,        /*!< +CMS ERROR */
    kModemAt_NoResponse,      /*!< No response */
    kModemAt_InvalidParam,    /*!< Invalid parameter */
} modem_at_result_t;

/*! @brief AT command callback function type */
typedef void (*modem_at_callback_t)(modem_at_result_t result, const char *response, void *param);

/*******************************************************************************
 * API
 ******************************************************************************/

#if defined(__cplusplus)
extern "C" {
#endif

/*!
 * @brief Initialize AT command module.
 *
 * @return true on success, false otherwise.
 */
bool Modem_AT_Init(void);

/*!
 * @brief Stop AT module and cancel any pending RX.
 * Should be called before starting PPP mode.
 */
void Modem_AT_Stop(void);

/*!
 * @brief Send AT command and wait for response (blocking).
 *
 * @param command     AT command string (without AT prefix if needed).
 * @param response    Buffer to store response.
 * @param responseSize Response buffer size.
 * @param timeoutMs   Timeout in milliseconds.
 *
 * @return AT command result.
 */
modem_at_result_t Modem_AT_SendCommand(const char *command, char *response, uint16_t responseSize, uint32_t timeoutMs);

/*!
 * @brief Send AT command with callback (non-blocking).
 *
 * @param command   AT command string.
 * @param callback  Callback function.
 * @param param     Callback parameter.
 * @param timeoutMs Timeout in milliseconds.
 *
 * @return true if command sent, false otherwise.
 */
bool Modem_AT_SendCommandAsync(const char *command, modem_at_callback_t callback, void *param, uint32_t timeoutMs);

/*!
 * @brief Check if modem is ready for AT commands.
 *
 * @return true if ready, false otherwise.
 */
bool Modem_AT_IsReady(void);

/*!
 * @brief Process pending AT command responses.
 *
 * Should be called periodically from main loop.
 */
void Modem_AT_Process(void);

/* Common AT commands */

/*!
 * @brief Send AT and check response.
 *
 * @return true if modem responds with OK.
 */
bool Modem_AT_Test(void);

/*!
 * @brief Check SIM card status (AT+CPIN?).
 *
 * @param status Buffer for status string.
 * @param size   Buffer size.
 *
 * @return true if SIM ready, false otherwise.
 */
bool Modem_AT_CheckSIM(char *status, uint16_t size);

/*!
 * @brief Check network registration (AT+CREG?).
 *
 * @param stat Buffer for registration status.
 * @param size Buffer size.
 *
 * @return AT command result.
 */
modem_at_result_t Modem_AT_CheckNetworkReg(char *stat, uint16_t size);

/*!
 * @brief Check signal quality (AT+CSQ).
 *
 * @param rssi Buffer for RSSI value string.
 * @param ber  Buffer for BER value string.
 * @param size Buffer size.
 *
 * @return AT command result.
 */
modem_at_result_t Modem_AT_GetSignalQuality(char *rssi, char *ber, uint16_t size);

/*!
 * @brief Get modem identification (ATI).
 *
 * @param info Buffer for identification info.
 * @param size Buffer size.
 *
 * @return AT command result.
 */
modem_at_result_t Modem_AT_GetIdentification(char *info, uint16_t size);

/*!
 * @brief Check EPS network registration (AT+CEREG?).
 *
 * @param stat Buffer for registration status.
 * @param size Buffer size.
 *
 * @return AT command result.
 */
modem_at_result_t Modem_AT_CheckEPSNetworkReg(char *stat, uint16_t size);

/*!
 * @brief Set PDP context (AT+CGDCONT).
 *
 * @param cid      Context ID (usually 1).
 * @param pdpType  PDP type ("IP" for IPv4).
 * @param apn      APN string.
 *
 * @return AT command result.
 */
modem_at_result_t Modem_AT_SetPDPContext(uint8_t cid, const char *pdpType, const char *apn);

/*!
 * @brief Dial PPP connection (ATD*99#).
 *
 * @param response Buffer for response.
 * @param size     Buffer size.
 *
 * @return AT command result.
 */
modem_at_result_t Modem_AT_DialPPP(char *response, uint16_t size);

/*******************************************************************************
 * Stage 2 Test Functions
 ******************************************************************************/

/*! @brief Test result structure */
typedef struct _modem_at_test_result
{
    bool atTestPassed;           /*!< AT command test passed */
    bool identPassed;            /*!< Modem identification passed */
    bool simTestPassed;          /*!< SIM card test passed */
    bool signalTestPassed;       /*!< Signal quality test passed */
    bool networkRegPassed;       /*!< Network registration test passed */
    char modemIdent[128];        /*!< Modem identification string */
    char simStatus[64];          /*!< SIM status string */
    int rssi;                    /*!< RSSI value */
    int ber;                     /*!< BER value */
    int networkStat;             /*!< Network registration stat */
    uint8_t totalPassed;         /*!< Total tests passed */
    uint8_t totalTests;          /*!< Total tests run */
} modem_at_test_result_t;

/*!
 * @brief Run Stage 2 AT command tests.
 *
 * This function tests AT communication with the modem and reports results.
 *
 * @param result Pointer to test result structure.
 *
 * @return true if all tests passed, false otherwise.
 */
bool Modem_AT_RunTests(modem_at_test_result_t *result);

/*!
 * @brief Print test results.
 *
 * @param result Pointer to test result structure.
 */
void Modem_AT_PrintTestResults(const modem_at_test_result_t *result);

#if defined(__cplusplus)
}
#endif

#endif /* _MODEM_AT_H_ */