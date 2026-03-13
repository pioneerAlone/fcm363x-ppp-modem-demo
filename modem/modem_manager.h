/*
 * Copyright 2025 NXP
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef __MODEM_MANAGER_H__
#define __MODEM_MANAGER_H__

#include "usb_host.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*! @brief Modem connection states */
typedef enum _modem_state
{
    kModemState_Idle = 0,           /*!< Waiting for device */
    kModemState_DeviceAttached,     /*!< Device just attached */
    kModemState_Testing,            /*!< Running AT command tests (Stage 2) */
    kModemState_TestComplete,       /*!< Tests completed */
    kModemState_Ready,              /*!< Modem ready for PPP */
    kModemState_Connecting,         /*!< PPP connection in progress */
    kModemState_Connected,          /*!< PPP connected */
    kModemState_Disconnected,       /*!< Device disconnected */
    kModemState_Error,              /*!< Error state */
} modem_state_t;

/*! @brief Modem device states (internal) */
typedef enum _modem_device_state
{
    kModemDeviceState_Idle = 0,
    kModemDeviceState_Attached,
    kModemDeviceState_SetInterface,
    kModemDeviceState_Ready,
    kModemDeviceState_Detached,
} modem_device_state_t;

/*! @brief Modem instance structure */
typedef struct _modem_instance
{
    modem_device_state_t deviceState;              /*!< Device state (USB level) */
    modem_state_t connState;                       /*!< Connection state (application level) */
    usb_device_handle deviceHandle;                /*!< USB device handle */
    usb_host_class_handle classHandle;             /*!< Vendor Specific class handle (PPP) */
    usb_host_class_handle atClassHandle;           /*!< Vendor Specific class handle (AT) */
    usb_host_interface_handle interfaceHandle;     /*!< Interface handle (PPP) */
    usb_host_interface_handle atInterfaceHandle;   /*!< AT interface handle */
    uint16_t vid;                                  /*!< USB Vendor ID */
    uint16_t pid;                                  /*!< USB Product ID */
    uint8_t interfaceNumber;                       /*!< PPP interface number */
    uint8_t atInterfaceNumber;                     /*!< AT interface number */
    uint8_t totalInterfaces;                       /*!< Total interfaces found */
    volatile bool atInterfaceReady;                /*!< AT interface ready flag */
    volatile bool pppInterfaceReady;               /*!< PPP interface ready flag */
} modem_instance_t;

/*******************************************************************************
 * API
 ******************************************************************************/

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * @brief Initializes the modem manager.
 *
 * @param hostHandle   The USB host handle.
 *
 * @retval kStatus_USB_Success        The modem manager is initialized successfully.
 */
usb_status_t Modem_Manager_Init(usb_host_handle hostHandle);

/*!
 * @brief USB Host event callback.
 *
 * @param deviceHandle         The device handle.
 * @param configurationHandle  The configuration handle.
 * @param eventCode            The event code.
 *
 * @retval kStatus_USB_Success        The event is handled successfully.
 */
usb_status_t Modem_Manager_HostEvent(usb_device_handle deviceHandle,
                                      usb_host_configuration_handle configurationHandle,
                                      uint32_t eventCode);

/*!
 * @brief Get current modem connection state.
 *
 * @return Current connection state.
 */
modem_state_t Modem_Manager_GetState(void);

/*!
 * @brief Set modem connection state.
 *
 * @param state New state.
 */
void Modem_Manager_SetState(modem_state_t state);

/*!
 * @brief Get the modem instance.
 *
 * @return Pointer to modem instance, NULL if not available.
 */
modem_instance_t *Modem_Manager_GetInstance(void);

/*!
 * @brief Check if modem device is ready (USB level).
 *
 * @return true if device ready, false otherwise.
 */
bool Modem_Manager_IsDeviceReady(void);

/*!
 * @brief Send data to modem via USB.
 *
 * @param buffer        Data buffer.
 * @param bufferLength  Data length.
 * @param callbackFn    Callback function.
 * @param callbackParam Callback parameter.
 *
 * @return USB status.
 */
usb_status_t Modem_Manager_Send(uint8_t *buffer, uint32_t bufferLength,
                                 transfer_callback_t callbackFn, void *callbackParam);

/*!
 * @brief Receive data from modem via USB.
 *
 * @param buffer        Data buffer.
 * @param bufferLength  Buffer length.
 * @param callbackFn    Callback function.
 * @param callbackParam Callback parameter.
 *
 * @return USB status.
 */
usb_status_t Modem_Manager_Recv(uint8_t *buffer, uint32_t bufferLength,
                                 transfer_callback_t callbackFn, void *callbackParam);

/*!
 * @brief Run modem state machine.
 *
 * Should be called periodically from main loop.
 */
void Modem_Manager_Process(void);

/*!
 * @brief Send data to AT interface via USB.
 *
 * @param buffer        Data buffer.
 * @param bufferLength  Data length.
 * @param callbackFn    Callback function.
 * @param callbackParam Callback parameter.
 *
 * @return USB status.
 */
usb_status_t Modem_Manager_AT_Send(uint8_t *buffer, uint32_t bufferLength,
                                    transfer_callback_t callbackFn, void *callbackParam);

/*!
 * @brief Receive data from AT interface via USB.
 *
 * @param buffer        Data buffer.
 * @param bufferLength  Buffer length.
 * @param callbackFn    Callback function.
 * @param callbackParam Callback parameter.
 *
 * @return USB status.
 */
usb_status_t Modem_Manager_AT_Recv(uint8_t *buffer, uint32_t bufferLength,
                                    transfer_callback_t callbackFn, void *callbackParam);

/*!
 * @brief Check if AT interface is ready.
 *
 * @return true if AT interface ready, false otherwise.
 */
bool Modem_Manager_IsATReady(void);

/*!
 * @brief Cancel pending AT interface transfer.
 *
 * @return USB status.
 */
usb_status_t Modem_Manager_AT_Cancel(void);

/*!
 * @brief Cancel pending PPP interface transfer.
 *
 * @return USB status.
 */
usb_status_t Modem_Manager_PPP_Cancel(void);

/*!
 * @brief Clear stall condition on PPP interface endpoint.
 *
 * @param endpointAddress  The endpoint address to clear stall.
 *
 * @return USB status.
 */
usb_status_t Modem_Manager_PPP_ClearStall(uint8_t endpointAddress);

/*!
 * @brief Send data to PPP interface via USB.
 * This interface can operate in both command mode (AT commands) and data mode (PPP frames).
 * After ATD*99# returns CONNECT, it automatically switches to data mode.
 *
 * @param buffer        Data buffer.
 * @param bufferLength  Data length.
 * @param callbackFn    Callback function.
 * @param callbackParam Callback parameter.
 *
 * @return USB status.
 */
usb_status_t Modem_Manager_PPP_Send(uint8_t *buffer, uint32_t bufferLength,
                                     transfer_callback_t callbackFn, void *callbackParam);

/*!
 * @brief Receive data from PPP interface via USB.
 * This interface can operate in both command mode (AT responses) and data mode (PPP frames).
 * After ATD*99# returns CONNECT, it automatically switches to data mode.
 *
 * @param buffer        Data buffer.
 * @param bufferLength  Buffer length.
 * @param callbackFn    Callback function.
 * @param callbackParam Callback parameter.
 *
 * @return USB status.
 */
usb_status_t Modem_Manager_PPP_Recv(uint8_t *buffer, uint32_t bufferLength,
                                     transfer_callback_t callbackFn, void *callbackParam);

/*!
 * @brief Re-initialize PPP interface after connection is established.
 * This may help reset USB state and resolve data toggle synchronization issues.
 *
 * @return USB status.
 */
usb_status_t Modem_Manager_PPP_Reinit(void);

#ifdef __cplusplus
}
#endif

#endif /* __MODEM_MANAGER_H__ */