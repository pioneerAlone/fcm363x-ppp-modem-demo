/*
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _APP_CONFIG_H_
#define _APP_CONFIG_H_

/* USB Host Configuration - must be included before usb_host.h */
#include "usb_host_config.h"

/* Include modem database for configuration */
#include "modem_db.h"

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

/* Default modem type - can be changed via menuconfig or compile option */
#ifndef CONFIG_MODEM_TYPE
#define CONFIG_MODEM_TYPE       MODEM_TYPE_EG800AK
#endif

/* Backward compatibility macros for legacy code */
#define MODEM_AT_INTERFACE      3
#define MODEM_PPP_INTERFACE     4

/* Debug options */
#define APP_DEBUG_UART            1

/* Network test configuration - set to 0 to disable network tests (for debugging) */
#ifndef CONFIG_ENABLE_NETWORK_TESTS
#define CONFIG_ENABLE_NETWORK_TESTS  1
#endif

#endif /* _APP_CONFIG_H_ */