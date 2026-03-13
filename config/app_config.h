/*
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _APP_CONFIG_H_
#define _APP_CONFIG_H_

/* USB Host Configuration - must be included before usb_host.h */
#include "usb_host_config.h"

/* Application configuration */

/* Module name */
#ifndef CONFIG_MOD_NAME
#define CONFIG_MOD_NAME "FCM363X"
#endif

/* OS Configuration */
#ifndef CONFIG_OS_MAX_PRIORITIES
#define CONFIG_OS_MAX_PRIORITIES 8
#endif

/* PPP Modem Configuration */
#define PPP_MODEM_APN_DEFAULT     "cmnet"
#define PPP_MODEM_DIAL_STRING   "ATD*99#"
#define PPP_MODEM_TIMEOUT_MS    30000

/*!
 * @brief Modem type enumeration
 *
 * Different Quectel modems have different USB interface layouts:
 * - EG800AK/EG800K: AT=Interface 3, PPP=Interface 4
 * - EG915Q/EG916Q/EG91xN: AT=Interface 2, PPP=Interface 3 (ECM mode)
 */
typedef enum {
    MODEM_TYPE_UNKNOWN = 0,
    MODEM_TYPE_EG800AK,      /* EG800AK/EG800K: AT=3, PPP=4 */
    MODEM_TYPE_EG915Q,       /* EG915Q/EG916Q/EG91xN: AT=2, PPP=3 (ECM mode) */
} modem_type_t;

/* Default modem type - can be changed via menuconfig or compile option */
#ifndef CONFIG_MODEM_TYPE
#define CONFIG_MODEM_TYPE       MODEM_TYPE_EG800AK
#endif

/*!
 * @brief Get AT interface number based on modem type
 */
#if (CONFIG_MODEM_TYPE == MODEM_TYPE_EG915Q)
#define MODEM_AT_INTERFACE      2
#define MODEM_PPP_INTERFACE     3
#else
#define MODEM_AT_INTERFACE      3
#define MODEM_PPP_INTERFACE     4
#endif

/* EG800AK USB Configuration */
#define EG800AK_VID               0x2C7C
#define EG800AK_PID               0x6002
#define EG800AK_AT_INTERFACE      3
#define EG800AK_MODEM_INTERFACE    4

/* EG915Q/EG916Q USB Configuration (ECM mode) */
#define EG915Q_VID                0x2C7C
#define EG915Q_PID                0x6007
#define EG915Q_AT_INTERFACE       2
#define EG915Q_PPP_INTERFACE      3

/* Debug options */
#define APP_DEBUG_UART            1

/* Network test configuration - set to 0 to disable network tests (for debugging) */
#ifndef CONFIG_ENABLE_NETWORK_TESTS
#define CONFIG_ENABLE_NETWORK_TESTS  1
#endif

#endif /* _APP_CONFIG_H_ */
