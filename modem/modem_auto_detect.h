/**
 * @file modem_auto_detect.h
 *
 * @brief Modem auto-detection and configuration
 *
 * Copyright 2025 Quectel
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef MODEM_AUTO_DETECT_H
#define MODEM_AUTO_DETECT_H

#include "modem_db.h"
#include "usb_host.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Modem auto-detection instance */
typedef struct _modem_auto_detect
{
    modem_type_t               detected_type;        /* Detected modem type */
    uint16_t                   vid;                  /* Vendor ID */
    uint16_t                   pid;                  /* Product ID */
    uint16_t                   bcd_device;           /* Device version */
    bool                       is_initialized;       /* Initialization flag */
} modem_auto_detect_t;

/*******************************************************************************
 * API
 ******************************************************************************/

/*!
 * @brief Initialize modem auto-detection
 *
 * @param instance  Pointer to auto-detect instance
 */
void Modem_AutoDetect_Init(modem_auto_detect_t *instance);

/*!
 * @brief Detect modem from USB device descriptor
 *
 * @param instance      Pointer to auto-detect instance
 * @param deviceHandle  USB device handle
 *
 * @return Detected modem type
 */
modem_type_t Modem_AutoDetect_FromDevice(modem_auto_detect_t *instance,
                                         usb_device_handle deviceHandle);

/*!
 * @brief Detect modem from VID/PID
 *
 * @param instance  Pointer to auto-detect instance
 * @param vid       Vendor ID
 * @param pid       Product ID
 *
 * @return Detected modem type
 */
modem_type_t Modem_AutoDetect_FromVIDPID(modem_auto_detect_t *instance,
                                          uint16_t vid,
                                          uint16_t pid);

/*!
 * @brief Get modem configuration for current detected modem
 *
 * @param instance  Pointer to auto-detect instance
 *
 * @return Pointer to modem configuration, or NULL if not detected
 */
const modem_config_t *Modem_AutoDetect_GetConfig(modem_auto_detect_t *instance);

/*!
 * @brief Get interface configuration for PPP
 *
 * @param instance  Pointer to auto-detect instance
 *
 * @return Pointer to interface configuration, or NULL if not found
 */
const modem_interface_config_t *Modem_AutoDetect_GetPPPInterface(modem_auto_detect_t *instance);

/*!
 * @brief Get interface configuration for AT commands
 *
 * @param instance  Pointer to auto-detect instance
 *
 * @return Pointer to interface configuration, or NULL if not found
 */
const modem_interface_config_t *Modem_AutoDetect_GetATInterface(modem_auto_detect_t *instance);

/*!
 * @brief Print detection result
 *
 * @param instance  Pointer to auto-detect instance
 */
void Modem_AutoDetect_PrintResult(modem_auto_detect_t *instance);

#ifdef __cplusplus
}
#endif

#endif /* MODEM_AUTO_DETECT_H */