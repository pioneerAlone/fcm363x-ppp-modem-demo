/*
 * Copyright 2025 NXP
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _MODEM_PPP_H_
#define _MODEM_PPP_H_

#include <stdint.h>
#include <stdbool.h>
#include "lwip/netif.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*! @brief PPP connection states */
typedef enum _ppp_state
{
    kPppState_Idle = 0,         /*!< PPP idle */
    kPppState_Dialing,          /*!< Dialing (ATD*99#) */
    kPppState_Connecting,       /*!< PPP negotiation */
    kPppState_Connected,        /*!< PPP connected */
    kPppState_Disconnecting,    /*!< PPP disconnecting */
    kPppState_Error,            /*!< PPP error */
} ppp_state_t;

/*! @brief PPP configuration */
typedef struct _ppp_config
{
    char apn[64];               /*!< APN name */
    char username[64];          /*!< PAP/CHAP username (optional) */
    char password[64];          /*!< PAP/CHAP password (optional) */
    uint8_t authType;           /*!< 0=none, 1=PAP, 2=CHAP */
    uint8_t maxRetries;         /*!< Maximum retry count for dialing (default: 5) */
} ppp_config_t;

/*! @brief PPP status callback function type */
typedef void (*ppp_status_callback_t)(ppp_state_t state, void *param);

/*******************************************************************************
 * API
 ******************************************************************************/

#if defined(__cplusplus)
extern "C" {
#endif

/*!
 * @brief Initialize PPP module.
 *
 * @return true on success, false otherwise.
 */
bool Modem_PPP_Init(void);

/*!
 * @brief Set PPP configuration.
 *
 * @param config PPP configuration.
 *
 * @return true on success, false otherwise.
 */
bool Modem_PPP_SetConfig(const ppp_config_t *config);

/*!
 * @brief Start PPP connection.
 *
 * This function initiates PPP dial-up sequence.
 *
 * @param callback Status callback function (can be NULL).
 * @param param    Callback parameter.
 *
 * @return true if started, false otherwise.
 */
bool Modem_PPP_Connect(ppp_status_callback_t callback, void *param);

/*!
 * @brief Disconnect PPP connection.
 *
 * @return true if disconnect initiated, false otherwise.
 */
bool Modem_PPP_Disconnect(void);

/*!
 * @brief Get current PPP state.
 *
 * @return Current PPP state.
 */
ppp_state_t Modem_PPP_GetState(void);

/*!
 * @brief Check if PPP is connected.
 *
 * @return true if connected, false otherwise.
 */
bool Modem_PPP_IsConnected(void);

/*!
 * @brief Get PPP network interface.
 *
 * @return Pointer to netif if connected, NULL otherwise.
 */
struct netif *Modem_PPP_GetNetif(void);

/*!
 * @brief Process PPP events.
 *
 * Should be called periodically from main loop.
 */
void Modem_PPP_Process(void);

/*!
 * @brief Get local IP address.
 *
 * @param ipBuf Buffer for IP address string.
 * @param size  Buffer size.
 *
 * @return true if IP available, false otherwise.
 */
bool Modem_PPP_GetLocalIP(char *ipBuf, uint16_t size);

/*!
 * @brief Get gateway IP address.
 *
 * @param ipBuf Buffer for IP address string.
 * @param size  Buffer size.
 *
 * @return true if IP available, false otherwise.
 */
bool Modem_PPP_GetGatewayIP(char *ipBuf, uint16_t size);

/*!
 * @brief Get DNS server IP addresses.
 *
 * @param dns1Buf Buffer for primary DNS.
 * @param dns2Buf Buffer for secondary DNS.
 * @param size    Buffer size.
 *
 * @return true if DNS available, false otherwise.
 */
bool Modem_PPP_GetDNS(char *dns1Buf, char *dns2Buf, uint16_t size);

#if defined(__cplusplus)
}
#endif

#endif /* _MODEM_PPP_H_ */
