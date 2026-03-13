/*
 * Copyright 2025 NXP
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "usb_host_config.h"
#include "usb_host.h"
#include "../config/app_config.h"
#include "../usb_host/usb_host_vendorspecific.h"
#include "modem_manager.h"
#include "modem_at.h"
#include "modem_ppp.h"
#include "fsl_debug_console.h"
#include "ql_os.h"
#include "ql_mem.h"
#include "ql_utils.h"
#include "network_tests.h"
#include <string.h>

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*! @brief EG800K USB Vendor ID */
#define EG800K_VID    0x2C7C

/*! @brief EG800K USB Product ID */
#define EG800K_PID    0x6002

/*! @brief EG915Q/EG916Q USB Product ID (ECM mode) */
#define EG915Q_PID    0x6007

/*! @brief Modem type detection based on PID */
#define IS_EG915Q_SERIES(pid)    ((pid) == EG915Q_PID)
#define IS_EG800AK_SERIES(pid)   ((pid) == EG800K_PID)

/*! @brief Get expected interface numbers based on modem type */
#if defined(CONFIG_MODEM_TYPE) && (CONFIG_MODEM_TYPE == MODEM_TYPE_EG915Q)
#define EXPECTED_AT_INTERFACE    2
#define EXPECTED_PPP_INTERFACE   3
#else
#define EXPECTED_AT_INTERFACE    3
#define EXPECTED_PPP_INTERFACE   4
#endif

/*******************************************************************************
 * Variables
 ******************************************************************************/

static modem_instance_t s_ModemInstance;
static usb_host_handle s_HostHandle;
static modem_state_t s_ConnState = kModemState_Idle;

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

static void ModemManager_SetInterfaceCallback(void *param, usb_host_transfer_t *transfer,
                                               usb_status_t status);
static void ModemManager_SetATInterfaceCallback(void *param, usb_host_transfer_t *transfer,
                                                 usb_status_t status);

/*******************************************************************************
 * Code
 ******************************************************************************/

/*!
 * @brief Set interface callback.
 */
static void ModemManager_SetInterfaceCallback(void *param, usb_host_transfer_t *transfer,
                                               usb_status_t status)
{
    modem_instance_t *modemInstance = (modem_instance_t *)param;

    PRINTF("\r\n========== SetInterface Callback (PPP) ==========\r\n");
    PRINTF("[Modem] Status: 0x%X\r\n", status);

    if (status == kStatus_USB_Success)
    {
        modemInstance->pppInterfaceReady = true;
        PRINTF("[Modem] >>> PPP Interface set successfully! <<<\r\n");

        /* Check if AT interface is also ready */
        if (modemInstance->atInterfaceReady)
        {
            modemInstance->deviceState = kModemDeviceState_Ready;
            PRINTF("[Modem] >>> All interfaces ready for communication <<<\r\n");
            s_ConnState = kModemState_DeviceAttached;
        }
    }
    else
    {
        PRINTF("[Modem] ERROR: Set PPP interface failed (0x%X)\r\n", status);
        modemInstance->deviceState = kModemDeviceState_Detached;
    }
}

/*!
 * @brief Set AT interface callback.
 */
static void ModemManager_SetATInterfaceCallback(void *param, usb_host_transfer_t *transfer,
                                                 usb_status_t status)
{
    modem_instance_t *modemInstance = (modem_instance_t *)param;

    PRINTF("\r\n========== SetInterface Callback (AT) ==========\r\n");
    PRINTF("[Modem] Status: 0x%X\r\n", status);

    if (status == kStatus_USB_Success)
    {
        modemInstance->atInterfaceReady = true;
        PRINTF("[Modem] >>> AT Interface set successfully! <<<\r\n");

        /* Check if PPP interface is also ready */
        if (modemInstance->pppInterfaceReady)
        {
            modemInstance->deviceState = kModemDeviceState_Ready;
            PRINTF("[Modem] >>> All interfaces ready for communication <<<\r\n");
            s_ConnState = kModemState_DeviceAttached;
        }
    }
    else
    {
        PRINTF("[Modem] ERROR: Set AT interface failed (0x%X)\r\n", status);
        /* Still try to continue with PPP interface */
    }
}

/*!
 * @brief Initializes the modem manager.
 */
usb_status_t Modem_Manager_Init(usb_host_handle hostHandle)
{
    if (hostHandle == NULL)
    {
        return kStatus_USB_InvalidParameter;
    }

    s_HostHandle = hostHandle;

    /* Initialize modem instance */
    memset(&s_ModemInstance, 0, sizeof(s_ModemInstance));
    s_ModemInstance.deviceState = kModemDeviceState_Idle;
    s_ModemInstance.connState = kModemState_Idle;

    /* Initialize AT command module */
    Modem_AT_Init();

    /* Configure PPP with APN for China Telecom (CTNET) */
    ppp_config_t pppConfig = {0};
    strncpy(pppConfig.apn, "CTNET", sizeof(pppConfig.apn) - 1);
    /* Empty username/password for China Telecom */
    pppConfig.authType = 0;  /* No authentication */
    Modem_PPP_SetConfig(&pppConfig);

    /* Initialize PPP module */
    Modem_PPP_Init();

    s_ConnState = kModemState_Idle;

    PRINTF("[Modem] Manager initialized\r\n");

    return kStatus_USB_Success;
}

/*!
 * @brief USB Host event callback.
 */
usb_status_t Modem_Manager_HostEvent(usb_device_handle deviceHandle,
                                      usb_host_configuration_handle configurationHandle,
                                      uint32_t eventCode)
{
    usb_status_t status = kStatus_USB_Success;
    uint8_t interfaceIndex;
    usb_host_configuration_t *configuration;
    usb_host_interface_t *interface;
    uint32_t infoValue;

    PRINTF("\r\n========== USB Host Event ==========\r\n");
    PRINTF("[Modem] Event: 0x%08lX\r\n", eventCode);

    switch (eventCode & 0xFFFF)
    {
        case kUSB_HostEventAttach:
            PRINTF("[Modem] === kUSB_HostEventAttach ===\r\n");
            configuration = (usb_host_configuration_t *)configurationHandle;
            PRINTF("[Modem] Configuration count: %d\r\n", configuration->configurationDesc->bConfigurationValue);
            PRINTF("[Modem] Interface count: %d\r\n", configuration->interfaceCount);

            /* Get VID/PID first */
            USB_HostHelperGetPeripheralInformation(deviceHandle, kUSB_HostGetDeviceVID, &infoValue);
            s_ModemInstance.vid = (uint16_t)infoValue;
            USB_HostHelperGetPeripheralInformation(deviceHandle, kUSB_HostGetDevicePID, &infoValue);
            s_ModemInstance.pid = (uint16_t)infoValue;

            /* Determine expected interface numbers based on modem type */
            uint8_t expectedAtIf;
            uint8_t expectedPppIf;
            if (IS_EG915Q_SERIES(s_ModemInstance.pid))
            {
                expectedAtIf = 2;   /* EG915Q: AT on Interface 2 */
                expectedPppIf = 3;  /* EG915Q: PPP on Interface 3 */
                PRINTF("[Modem] Detected EG915Q/EG916Q series (PID=0x%04X)\r\n", s_ModemInstance.pid);
            }
            else
            {
                expectedAtIf = 3;   /* EG800AK: AT on Interface 3 */
                expectedPppIf = 3;  /* EG915Q: PPP on Interface 3, EG800AK: PPP on Interface 4 */
                PRINTF("[Modem] Detected EG800AK series (PID=0x%04X)\r\n", s_ModemInstance.pid);
            }

            /* Scan all interfaces */
            s_ModemInstance.totalInterfaces = configuration->interfaceCount;
            for (interfaceIndex = 0; interfaceIndex < configuration->interfaceCount; interfaceIndex++)
            {
                interface = &configuration->interfaceList[interfaceIndex];
                PRINTF("[Modem] Interface[%d]: Class=0x%02X, SubClass=0x%02X, Protocol=0x%02X, EPCount=%d, IfNum=%d\r\n",
                       interfaceIndex,
                       interface->interfaceDesc->bInterfaceClass,
                       interface->interfaceDesc->bInterfaceSubClass,
                       interface->interfaceDesc->bInterfaceProtocol,
                       interface->interfaceDesc->bNumEndpoints,
                       interface->interfaceDesc->bInterfaceNumber);

                /* Check for Vendor Specific class (0xFF) */
                if (interface->interfaceDesc->bInterfaceClass == 0xFF)
                {
                    uint8_t ifNum = interface->interfaceDesc->bInterfaceNumber;

                    PRINTF("[Modem]   -> Vendor Specific interface %d found\r\n", ifNum);

                    /* Identify AT and PPP interfaces based on expected numbers */
                    if (ifNum == expectedAtIf)
                    {
                        s_ModemInstance.atInterfaceHandle = interface;
                        s_ModemInstance.atInterfaceNumber = ifNum;
                        PRINTF("[Modem]   -> AT interface identified (IfNum=%d)\r\n", ifNum);
                    }
                    else if (ifNum == expectedPppIf)
                    {
                        s_ModemInstance.interfaceHandle = interface;
                        s_ModemInstance.interfaceNumber = ifNum;
                        PRINTF("[Modem]   -> PPP interface identified (IfNum=%d)\r\n", ifNum);
                    }
                    else if (s_ModemInstance.atInterfaceHandle == NULL)
                    {
                        /* Fallback: use first Vendor Specific interface as AT */
                        s_ModemInstance.atInterfaceHandle = interface;
                        s_ModemInstance.atInterfaceNumber = ifNum;
                        PRINTF("[Modem]   -> Using as AT interface (fallback, IfNum=%d)\r\n", ifNum);
                    }
                    else if (s_ModemInstance.interfaceHandle == NULL)
                    {
                        /* Fallback: use second Vendor Specific interface as PPP */
                        s_ModemInstance.interfaceHandle = interface;
                        s_ModemInstance.interfaceNumber = ifNum;
                        PRINTF("[Modem]   -> Using as PPP interface (fallback, IfNum=%d)\r\n", ifNum);
                    }

                    s_ModemInstance.deviceHandle = deviceHandle;
                    s_ModemInstance.deviceState = kModemDeviceState_Attached;
                }
            }

            /* Check if we found the device */
            if (s_ModemInstance.deviceHandle != NULL)
            {
                PRINTF("[Modem] >>> Modem detected <<<\r\n");
                PRINTF("[Modem]     VID=0x%04X, PID=0x%04X\r\n", s_ModemInstance.vid, s_ModemInstance.pid);
                PRINTF("[Modem]     AT Interface: %d\r\n", s_ModemInstance.atInterfaceNumber);
                PRINTF("[Modem]     PPP Interface: %d\r\n", s_ModemInstance.interfaceNumber);

                if (IS_EG915Q_SERIES(s_ModemInstance.pid))
                {
                    PRINTF("[Modem]     Device: EG915Q/EG916Q series\r\n");
                }
                else if (IS_EG800AK_SERIES(s_ModemInstance.pid))
                {
                    PRINTF("[Modem]     Device: EG800AK series\r\n");
                }
                status = kStatus_USB_Success;
            }
            else
            {
                PRINTF("[Modem] No Vendor Specific interface found\r\n");
                status = kStatus_USB_NotSupported;
            }
            break;

        case kUSB_HostEventNotSupported:
            PRINTF("[Modem] === kUSB_HostEventNotSupported ===\r\n");
            PRINTF("[Modem] Device class not supported by any driver\r\n");
            break;

        case kUSB_HostEventEnumerationDone:
            PRINTF("[Modem] === kUSB_HostEventEnumerationDone ===\r\n");
            if (s_ModemInstance.deviceState == kModemDeviceState_Attached)
            {
                /* Initialize AT interface first */
                if (s_ModemInstance.atInterfaceHandle != NULL)
                {
                    PRINTF("[Modem] Initializing AT interface driver...\r\n");
                    status = USB_HostVendorSpecificInit(s_ModemInstance.deviceHandle,
                                                         &s_ModemInstance.atClassHandle);
                    if (status != kStatus_USB_Success)
                    {
                        PRINTF("[Modem] ERROR: USB_HostVendorSpecificInit (AT) failed (0x%X)\r\n", status);
                    }
                    else
                    {
                        PRINTF("[Modem] AT driver initialized OK\r\n");
                        s_ModemInstance.deviceState = kModemDeviceState_SetInterface;
                        PRINTF("[Modem] Setting AT interface %d...\r\n", s_ModemInstance.atInterfaceNumber);
                        status = USB_HostVendorSpecificSetInterface(s_ModemInstance.atClassHandle,
                                                                    s_ModemInstance.atInterfaceHandle,
                                                                    0,
                                                                    ModemManager_SetATInterfaceCallback,
                                                                    &s_ModemInstance);
                        if (status != kStatus_USB_Success)
                        {
                            PRINTF("[Modem] ERROR: Set AT interface failed (0x%X)\r\n", status);
                        }
                    }
                }

                /* Initialize PPP interface */
                if (s_ModemInstance.interfaceHandle != NULL)
                {
                    PRINTF("[Modem] Initializing PPP interface driver...\r\n");
                    status = USB_HostVendorSpecificInit(s_ModemInstance.deviceHandle,
                                                         &s_ModemInstance.classHandle);
                    if (status != kStatus_USB_Success)
                    {
                        PRINTF("[Modem] ERROR: USB_HostVendorSpecificInit (PPP) failed (0x%X)\r\n", status);
                    }
                    else
                    {
                        PRINTF("[Modem] PPP driver initialized OK\r\n");
                        PRINTF("[Modem] Setting PPP interface %d...\r\n", s_ModemInstance.interfaceNumber);
                        status = USB_HostVendorSpecificSetInterface(s_ModemInstance.classHandle,
                                                                    s_ModemInstance.interfaceHandle,
                                                                    0,
                                                                    ModemManager_SetInterfaceCallback,
                                                                    &s_ModemInstance);
                        if (status != kStatus_USB_Success)
                        {
                            PRINTF("[Modem] ERROR: Set PPP interface failed (0x%X)\r\n", status);
                        }
                    }
                }
            }
            else
            {
                PRINTF("[Modem] No pending device to enumerate\r\n");
            }
            break;

        case kUSB_HostEventDetach:
            PRINTF("[Modem] === kUSB_HostEventDetach ===\r\n");
            PRINTF("[Modem] Device removed, cleaning up...\r\n");
            
            /* Deinitialize AT class driver */
            if (s_ModemInstance.atClassHandle != NULL)
            {
                PRINTF("[Modem] Deinitializing AT driver...\r\n");
                usb_status_t deinitStatus = USB_HostVendorSpecificDeinit(s_ModemInstance.atClassHandle);
                if (deinitStatus != kStatus_USB_Success)
                {
                    PRINTF("[Modem] WARNING: AT Deinit failed (0x%X)\r\n", deinitStatus);
                }
                s_ModemInstance.atClassHandle = NULL;
            }
            
            /* Deinitialize PPP class driver */
            if (s_ModemInstance.classHandle != NULL)
            {
                PRINTF("[Modem] Deinitializing PPP driver...\r\n");
                usb_status_t deinitStatus = USB_HostVendorSpecificDeinit(s_ModemInstance.classHandle);
                if (deinitStatus != kStatus_USB_Success)
                {
                    PRINTF("[Modem] WARNING: PPP Deinit failed (0x%X)\r\n", deinitStatus);
                }
                s_ModemInstance.classHandle = NULL;
            }
            
            /* Close AT interface */
            if (s_ModemInstance.atInterfaceHandle != NULL)
            {
                PRINTF("[Modem] Closing AT interface...\r\n");
                usb_status_t closeStatus = USB_HostCloseDeviceInterface(s_ModemInstance.deviceHandle,
                                                                         s_ModemInstance.atInterfaceHandle);
                if (closeStatus != kStatus_USB_Success)
                {
                    PRINTF("[Modem] WARNING: Close AT interface failed (0x%X)\r\n", closeStatus);
                }
            }
            
            /* Close PPP interface - required for USB Host to re-enable port change interrupt */
            if (s_ModemInstance.interfaceHandle != NULL)
            {
                PRINTF("[Modem] Closing PPP interface...\r\n");
                usb_status_t closeStatus = USB_HostCloseDeviceInterface(s_ModemInstance.deviceHandle, 
                                                                         s_ModemInstance.interfaceHandle);
                if (closeStatus != kStatus_USB_Success)
                {
                    PRINTF("[Modem] WARNING: Close PPP interface failed (0x%X)\r\n", closeStatus);
                }
            }
            
            /* Reset all state */
            s_ModemInstance.deviceState = kModemDeviceState_Idle;
            s_ModemInstance.deviceHandle = NULL;
            s_ModemInstance.interfaceHandle = NULL;
            s_ModemInstance.atInterfaceHandle = NULL;
            s_ModemInstance.interfaceNumber = 0;
            s_ModemInstance.atInterfaceNumber = 0;
            s_ModemInstance.totalInterfaces = 0;
            s_ModemInstance.vid = 0;
            s_ModemInstance.pid = 0;
            s_ModemInstance.atInterfaceReady = false;
            s_ModemInstance.pppInterfaceReady = false;
            s_ConnState = kModemState_Disconnected;
            
            PRINTF("[Modem] Cleanup complete, ready for new device\r\n");
            break;

        case kUSB_HostEventEnumerationFail:
            PRINTF("[Modem] === kUSB_HostEventEnumerationFail ===\r\n");
            PRINTF("[Modem] Device enumeration failed, resetting...\r\n");
            s_ModemInstance.deviceState = kModemDeviceState_Idle;
            break;

        case kUSB_HostEventSuspended:
            PRINTF("[Modem] === kUSB_HostEventSuspended ===\r\n");
            PRINTF("[Modem] USB bus/device suspended\r\n");
            break;

        case kUSB_HostEventNotSuspended:
            PRINTF("[Modem] === kUSB_HostEventNotSuspended ===\r\n");
            PRINTF("[Modem] USB suspend failed\r\n");
            break;

        case kUSB_HostEventDetectResume:
            PRINTF("[Modem] === kUSB_HostEventDetectResume ===\r\n");
            PRINTF("[Modem] Resume signal detected\r\n");
            break;

        case kUSB_HostEventResumed:
            PRINTF("[Modem] === kUSB_HostEventResumed ===\r\n");
            PRINTF("[Modem] USB bus/device resumed\r\n");
            break;

        default:
            break;
    }

    return status;
}

/*!
 * @brief Get current modem connection state.
 */
modem_state_t Modem_Manager_GetState(void)
{
    return s_ConnState;
}

/*!
 * @brief Set modem connection state.
 */
void Modem_Manager_SetState(modem_state_t state)
{
    s_ConnState = state;
}

/*!
 * @brief Get the modem instance.
 */
modem_instance_t *Modem_Manager_GetInstance(void)
{
    if (s_ModemInstance.deviceState == kModemDeviceState_Ready)
    {
        return &s_ModemInstance;
    }
    return NULL;
}

/*!
 * @brief Check if modem device is ready (USB level).
 */
bool Modem_Manager_IsDeviceReady(void)
{
    return s_ModemInstance.deviceState == kModemDeviceState_Ready;
}

/*!
 * @brief Send data to modem via USB.
 */
usb_status_t Modem_Manager_Send(uint8_t *buffer, uint32_t bufferLength,
                                 transfer_callback_t callbackFn, void *callbackParam)
{
    if (s_ModemInstance.classHandle == NULL)
    {
        return kStatus_USB_InvalidHandle;
    }

    return USB_HostVendorSpecificSend(s_ModemInstance.classHandle, buffer, 
                                       bufferLength, callbackFn, callbackParam);
}

/*!
 * @brief Receive data from modem via USB.
 */
usb_status_t Modem_Manager_Recv(uint8_t *buffer, uint32_t bufferLength,
                                 transfer_callback_t callbackFn, void *callbackParam)
{
    if (s_ModemInstance.classHandle == NULL)
    {
        return kStatus_USB_InvalidHandle;
    }

    return USB_HostVendorSpecificRecv(s_ModemInstance.classHandle, buffer, 
                                       bufferLength, callbackFn, callbackParam);
}

/*!
 * @brief Send data to AT interface via USB.
 */
usb_status_t Modem_Manager_AT_Send(uint8_t *buffer, uint32_t bufferLength,
                                    transfer_callback_t callbackFn, void *callbackParam)
{
    if (s_ModemInstance.atClassHandle == NULL)
    {
        PRINTF("[Modem] AT_Send Error: atClassHandle is NULL\r\n");
        return kStatus_USB_InvalidHandle;
    }

    return USB_HostVendorSpecificSend(s_ModemInstance.atClassHandle, buffer, 
                                       bufferLength, callbackFn, callbackParam);
}

/*!
 * @brief Receive data from AT interface via USB.
 */
usb_status_t Modem_Manager_AT_Recv(uint8_t *buffer, uint32_t bufferLength,
                                    transfer_callback_t callbackFn, void *callbackParam)
{
    if (s_ModemInstance.atClassHandle == NULL)
    {
        PRINTF("[Modem] AT_Recv Error: atClassHandle is NULL\r\n");
        return kStatus_USB_InvalidHandle;
    }

    return USB_HostVendorSpecificRecv(s_ModemInstance.atClassHandle, buffer, 
                                       bufferLength, callbackFn, callbackParam);
}

/*!
 * @brief Cancel pending AT interface transfer.
 */
usb_status_t Modem_Manager_AT_Cancel(void)
{
    if (s_ModemInstance.atClassHandle == NULL)
    {
        return kStatus_USB_InvalidHandle;
    }

    /* Cancel IN endpoint (RX) */
    return USB_HostVendorSpecificCancel(s_ModemInstance.atClassHandle, 0x86);
}

/*!
 * @brief Cancel pending PPP interface transfer.
 */
usb_status_t Modem_Manager_PPP_Cancel(void)
{
    if (s_ModemInstance.classHandle == NULL)
    {
        return kStatus_USB_InvalidHandle;
    }

    /* Cancel IN endpoint (RX) - PPP interface uses EP 0x87 for EG915Q (Interface 3) */
    return USB_HostVendorSpecificCancel(s_ModemInstance.classHandle, 0x87);
}

/*!
 * @brief Clear stall condition on PPP interface endpoint.
 */
usb_status_t Modem_Manager_PPP_ClearStall(uint8_t endpointAddress)
{
    if (s_ModemInstance.classHandle == NULL)
    {
        return kStatus_USB_InvalidHandle;
    }

    return USB_HostVendorSpecificClearStall(s_ModemInstance.classHandle, endpointAddress);
}

/*!
 * @brief Send data to PPP interface (Interface 3/4) via USB.
 */
usb_status_t Modem_Manager_PPP_Send(uint8_t *buffer, uint32_t bufferLength,
                                     transfer_callback_t callbackFn, void *callbackParam)
{
    if (s_ModemInstance.classHandle == NULL)
    {
        PRINTF("[Modem] PPP_Send Error: classHandle is NULL\r\n");
        return kStatus_USB_InvalidHandle;
    }

    return USB_HostVendorSpecificSend(s_ModemInstance.classHandle, buffer,
                                       bufferLength, callbackFn, callbackParam);
}

/*!
 * @brief Receive data from PPP interface (Interface 3/4) via USB.
 */
usb_status_t Modem_Manager_PPP_Recv(uint8_t *buffer, uint32_t bufferLength,
                                     transfer_callback_t callbackFn, void *callbackParam)
{
    if (s_ModemInstance.classHandle == NULL)
    {
        PRINTF("[Modem] PPP_Recv Error: classHandle is NULL\r\n");
        return kStatus_USB_InvalidHandle;
    }

    return USB_HostVendorSpecificRecv(s_ModemInstance.classHandle, buffer,
                                       bufferLength, callbackFn, callbackParam);
}

/*!
 * @brief Re-initialize PPP interface after connection is established.
 * This cancels pending transfers and restarts the RX to help reset USB state.
 */
usb_status_t Modem_Manager_PPP_Reinit(void)
{
    if (s_ModemInstance.classHandle == NULL)
    {
        PRINTF("[Modem] PPP_Reinit Error: classHandle is NULL\r\n");
        return kStatus_USB_InvalidHandle;
    }

    PRINTF("[Modem] PPP_Reinit: Cancelling pending transfers...\r\n");

    /* Cancel any pending RX transfer - PPP interface uses EP 0x87 for EG915Q (Interface 3) */
    usb_status_t status = USB_HostVendorSpecificCancel(s_ModemInstance.classHandle, 0x87);
    if (status != kStatus_USB_Success && status != kStatus_USB_Error)
    {
        PRINTF("[Modem] PPP_Reinit: Cancel RX failed (0x%X)\r\n", status);
    }

    /* Small delay to allow USB to settle */
    ql_os_task_sleep_ms(10);

    PRINTF("[Modem] PPP_Reinit: Reinit complete\r\n");
    return kStatus_USB_Success;
}

/*!
 * @brief Check if AT interface is ready.
 */
bool Modem_Manager_IsATReady(void)
{
    return s_ModemInstance.atInterfaceReady && (s_ModemInstance.atClassHandle != NULL);
}

/*******************************************************************************
 * Network Testing Functions
 ******************************************************************************/

/*!
 * @brief Perform TCP download speed test.
 */
/*!
 * @brief Perform UDP uplink speed test.
 */
/*! @brief Run modem state/*!
 * @brief Display network connection information.
 */
static void display_network_info(void)
{
    char localIP[32] = {0};
    char gatewayIP[32] = {0};
    char dns1[32] = {0};
    char dns2[32] = {0};
    
    PRINTF("\r\n========================================\r\n");
    PRINTF("[Network] Connection Information\r\n");
    PRINTF("========================================\r\n");
    
    /* Get IP addresses */
    if (Modem_PPP_GetLocalIP(localIP, sizeof(localIP)))
    {
        PRINTF("Local IP:      %s\r\n", localIP);
    }
    
    if (Modem_PPP_GetGatewayIP(gatewayIP, sizeof(gatewayIP)))
    {
        PRINTF("Gateway IP:    %s\r\n", gatewayIP);
    }
    
    if (Modem_PPP_GetDNS(dns1, dns2, sizeof(dns1)))
    {
        PRINTF("DNS Server 1:  %s\r\n", dns1);
        PRINTF("DNS Server 2:  %s\r\n", dns2);
    }
    
    PRINTF("\r\n");
    PRINTF("[Network] Starting network tests...\r\n");
    PRINTF("========================================\r\n");
}

/*!
 * @brief Run network connectivity tests.
 */
static void run_network_tests(void)
{
    static bool testsRun = false;
    
    if (testsRun)
    {
        return;
    }
    
    testsRun = true;
    
    /* Display network information */
    display_network_info();
    
#if !CONFIG_ENABLE_NETWORK_TESTS
    /* Network tests disabled - just keep PPP connected */
    PRINTF("\r\n========================================\r\n");
    PRINTF("[Test] Network tests DISABLED\r\n");
    PRINTF("[Test] PPP connection is active\r\n");
    PRINTF("[Test] Waiting for user intervention...\r\n");
    PRINTF("========================================\r\n");
    
    /* Stay here - PPP is connected but no tests running */
    while(1)
    {
        ql_os_task_sleep_ms(5000);
        PRINTF("[Test] PPP still connected, waiting...\r\n");
    }
#else
    /* Run all network tests using the network_tests module */
    Network_Test_RunAll();
#endif
}

/*!
 * @brief Run modem state machine.
 */
void Modem_Manager_Process(void)
{
    static modem_at_test_result_t testResult;
    static bool testsComplete = false;
    
    switch (s_ConnState)
    {
        case kModemState_Idle:
            /* Waiting for device */
            break;

        case kModemState_DeviceAttached:
            PRINTF("\r\n========================================\r\n");
            PRINTF("[Modem] Device attached, starting Stage 2 tests...\r\n");
            PRINTF("========================================\r\n");
            testsComplete = false;
            s_ConnState = kModemState_Testing;
            break;

        case kModemState_Testing:
            /* Run AT command tests */
            if (Modem_AT_RunTests(&testResult))
            {
                testsComplete = true;
                s_ConnState = kModemState_TestComplete;
            }
            else
            {
                /* Tests failed - stay in testing state and retry after delay */
                PRINTF("[Modem] Tests failed, will retry in 5 seconds...\r\n");
                ql_os_task_sleep_ms(5000);
                /* Re-run tests */
            }
            break;

        case kModemState_TestComplete:
            /* Tests passed, wait for user to proceed to Stage 3 */
            PRINTF("\r\n[Modem] Stage 2 tests complete.\r\n");
            PRINTF("[Modem] Waiting 5 seconds before Stage 3...\r\n");
            ql_os_task_sleep_ms(5000);
            s_ConnState = kModemState_Ready;
            break;

        case kModemState_Ready:
            /* Modem ready, waiting for PPP connect command */
            PRINTF("\r\n========================================\r\n");
            PRINTF("[Modem] Ready for PPP connection (Stage 3)\r\n");
            PRINTF("========================================\r\n");
            ql_os_task_sleep_ms(3000);
            s_ConnState = kModemState_Connecting;
            break;

        case kModemState_Connecting:
            PRINTF("\r\n[Modem] Starting PPP connection...\r\n");
            if (Modem_PPP_Connect(NULL, NULL))
            {
                /* PPP module handles the rest, wait for connection */
                s_ConnState = kModemState_Connected;
            }
            else
            {
                s_ConnState = kModemState_Error;
            }
            break;

        case kModemState_Connected:
            /* PPP connected, process data */
            Modem_PPP_Process();
            
            /* Run network tests only when PPP is fully connected */
            if (Modem_PPP_IsConnected())
            {
                run_network_tests();
            }
            break;

        case kModemState_Disconnected:
            PRINTF("[Modem] Disconnected\r\n");
            Modem_PPP_Disconnect();
            s_ConnState = kModemState_Idle;
            break;

        case kModemState_Error:
            PRINTF("[Modem] Error state, waiting for device reattach...\r\n");
            break;
    }
}