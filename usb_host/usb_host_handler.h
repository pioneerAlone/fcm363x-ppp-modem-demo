/*
 * Copyright 2025 NXP
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _USB_HOST_HANDLER_H_
#define _USB_HOST_HANDLER_H_

#include "usb_host.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*! @brief USB Host task stack size */
#define USB_HOST_HANDLER_TASK_STACK_SIZE  2048

/*! @brief USB Host task priority */
#define USB_HOST_HANDLER_TASK_PRIORITY    (3)

/*******************************************************************************
 * API
 ******************************************************************************/

#if defined(__cplusplus)
extern "C" {
#endif

/*!
 * @brief Initialize USB Host handler.
 *
 * This function initializes USB Host controller and creates the USB Host task.
 * It should be called after BOARD_InitHardware().
 *
 * @return kStatus_USB_Success on success, error code otherwise.
 */
usb_status_t USB_HostHandler_Init(void);

/*!
 * @brief Get USB Host handle.
 *
 * @return USB Host handle.
 */
usb_host_handle USB_HostHandler_GetHandle(void);

/*!
 * @brief Check if USB Host is initialized.
 *
 * @return true if initialized, false otherwise.
 */
bool USB_HostHandler_IsInitialized(void);

#if defined(__cplusplus)
}
#endif

#endif /* _USB_HOST_HANDLER_H_ */
