/*
 * Copyright 2025 NXP
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "usb_host_config.h"
#include "usb_host.h"
#include "usb_host_handler.h"
#include "modem_manager.h"
#include "fsl_debug_console.h"
#include "ql_os.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*******************************************************************************
 * Variables
 ******************************************************************************/

usb_host_handle g_hostHandle = NULL;
static bool s_HostInitialized = false;
static ql_task_t s_UsbHostTaskHandle = NULL;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

extern void USB_HostTaskFn(void *param);
static void USB_HostHandler_Task(void *param);

/*******************************************************************************
 * Code
 ******************************************************************************/

/*!
 * @brief USB Host task function.
 *
 * This task handles USB Host events.
 *
 * @param param USB host handle.
 */
static void USB_HostHandler_Task(void *param)
{
    usb_host_handle hostHandle = (usb_host_handle)param;

    while (1)
    {
        USB_HostTaskFn(hostHandle);
    }
}

/*!
 * @brief Initialize USB Host handler.
 */
usb_status_t USB_HostHandler_Init(void)
{
    usb_status_t status;

    PRINTF("\r\n========================================\r\n");
    PRINTF("    PPP Modem Demo - USB Host Init\r\n");
    PRINTF("========================================\r\n");

    if (s_HostInitialized)
    {
        PRINTF("[USB] Host already initialized\r\n");
        return kStatus_USB_Success;
    }

    PRINTF("[USB] Step 1: Initialize USB Host clock...\r\n");
    /* Initialize USB Host clock (implemented in hardware_init.c) */
    extern void USB_HostClockInit(void);
    USB_HostClockInit();
    PRINTF("[USB]       Clock init OK\r\n");

    PRINTF("[USB] Step 2: Initialize USB Host stack (EHCI)...\r\n");
    /* Initialize USB Host stack */
    status = USB_HostInit(kUSB_ControllerEhci0, &g_hostHandle, Modem_Manager_HostEvent);
    if (status != kStatus_USB_Success)
    {
        PRINTF("[USB] ERROR: USB_HostInit failed (0x%x)\r\n", status);
        return status;
    }
    PRINTF("[USB]       Host stack init OK, handle=0x%p\r\n", g_hostHandle);

    PRINTF("[USB] Step 3: Enable USB Host interrupts...\r\n");
    /* Enable USB Host interrupts (implemented in hardware_init.c) */
    extern void USB_HostIsrEnable(void);
    USB_HostIsrEnable();
    PRINTF("[USB]       Interrupts enabled\r\n");

    PRINTF("[USB] Step 4: Initialize Modem Manager...\r\n");
    /* Initialize modem manager */
    Modem_Manager_Init(g_hostHandle);
    PRINTF("[USB]       Modem Manager OK\r\n");

    PRINTF("[USB] Step 5: Create USB Host task...\r\n");
    /* Create USB Host task */
    if (ql_os_task_create(&s_UsbHostTaskHandle, USB_HOST_HANDLER_TASK_STACK_SIZE,
                         USB_HOST_HANDLER_TASK_PRIORITY, "usb_host_task",
                         USB_HostHandler_Task, g_hostHandle) != QL_OS_OK)
    {
        PRINTF("[USB] ERROR: Failed to create USB Host task\r\n");
        USB_HostDeinit(g_hostHandle);
        g_hostHandle = NULL;
        return kStatus_USB_Error;
    }
    PRINTF("[USB]       Task created OK\r\n");

    s_HostInitialized = true;
    PRINTF("\r\n[USB] >>> USB Host initialized successfully <<<\r\n");
    PRINTF("[USB] Waiting for EG800AK modem (VID=0x%04X, PID=0x%04X)...\r\n", 0x2C7C, 0x6002);
    PRINTF("[USB] Please connect the modem to USB port\r\n\r\n");

    return kStatus_USB_Success;
}

/*!
 * @brief Get USB Host handle.
 */
usb_host_handle USB_HostHandler_GetHandle(void)
{
    return g_hostHandle;
}

/*!
 * @brief Check if USB Host is initialized.
 */
bool USB_HostHandler_IsInitialized(void)
{
    return s_HostInitialized;
}
