/*
 * Copyright 2025 NXP
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef __USB_HOST_VENDORSPECIFIC_H__
#define __USB_HOST_VENDORSPECIFIC_H__

#include "usb_host.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*! @brief Vendor Specific class code */
#define USB_HOST_VENDORSPECIFIC_CLASS_CODE (0xFFU)

/*! @brief EG800K USB VID/PID */
#define EG800K_USB_VID (0x2C7CU)
#define EG800K_USB_PID (0x6002U)

/*! @brief EG915Q/EG916Q USB VID/PID (ECM mode) */
#define EG915Q_USB_VID (0x2C7CU)
#define EG915Q_USB_PID (0x6007U)

/*! @brief Vendor Specific instance structure */
typedef struct _usb_host_vendorspecific_instance
{
    usb_host_handle hostHandle;                       /*!< The handle of the USB host */
    usb_device_handle deviceHandle;                   /*!< The handle of the USB device */
    usb_host_interface_handle interfaceHandle;        /*!< The interface handle */
    usb_host_pipe_handle controlPipe;                 /*!< Control pipe */
    usb_host_pipe_handle inPipe;                      /*!< Bulk IN pipe */
    usb_host_pipe_handle outPipe;                     /*!< Bulk OUT pipe */
    uint16_t bulkInPacketSize;                        /*!< Bulk IN max packet size */
    uint16_t bulkOutPacketSize;                       /*!< Bulk OUT max packet size */
    uint8_t inEndpoint;                               /*!< Bulk IN endpoint address */
    uint8_t outEndpoint;                              /*!< Bulk OUT endpoint address */
    uint8_t interfaceNumber;                          /*!< Interface number */
    void *inCallbackParam;                            /*!< Bulk IN callback parameter */
    void *outCallbackParam;                           /*!< Bulk OUT callback parameter */
    transfer_callback_t inCallbackFn;                 /*!< Bulk IN callback function */
    transfer_callback_t outCallbackFn;                /*!< Bulk OUT callback function */
    usb_host_transfer_t *controlTransfer;             /*!< Ongoing control transfer */
    host_inner_transfer_callback_t setInterfaceCallback; /*!< SetInterface callback function */
    void *setInterfaceCallbackParam;                  /*!< SetInterface callback parameter */
} usb_host_vendorspecific_instance_t;

/*! @brief Vendor Specific status codes */
typedef enum _usb_host_vendorspecific_status
{
    kStatus_USB_VendorSpec_Success = 0,
    kStatus_USB_VendorSpec_Error,
    kStatus_USB_VendorSpec_Busy,
    kStatus_USB_VendorSpec_InvalidParam,
} usb_host_vendorspecific_status_t;

/*******************************************************************************
 * API
 ******************************************************************************/

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * @brief Initializes the Vendor Specific instance.
 *
 * This function allocates resources for the Vendor Specific instance.
 *
 * @param deviceHandle   The device handle.
 * @param classHandle    Returns class handle.
 *
 * @retval kStatus_USB_Success        The device is initialized successfully.
 * @retval kStatus_USB_AllocFail      Allocate memory fail.
 */
usb_status_t USB_HostVendorSpecificInit(usb_device_handle deviceHandle,
                                         usb_host_class_handle *classHandle);

/*!
 * @brief Deinitializes the Vendor Specific instance.
 *
 * @param classHandle   The class handle.
 *
 * @retval kStatus_USB_Success        The device is deinitialized successfully.
 */
usb_status_t USB_HostVendorSpecificDeinit(usb_host_class_handle classHandle);

/*!
 * @brief Sets the interface.
 *
 * @param classHandle      The class handle.
 * @param interfaceHandle  The interface handle.
 * @param alternateSetting The alternate setting value.
 * @param callbackFn       Callback function.
 * @param callbackParam    Callback parameter.
 *
 * @retval kStatus_USB_Success        The interface is set successfully.
 */
usb_status_t USB_HostVendorSpecificSetInterface(usb_host_class_handle classHandle,
                                                 usb_host_interface_handle interfaceHandle,
                                                 uint8_t alternateSetting,
                                                 host_inner_transfer_callback_t callbackFn,
                                                 void *callbackParam);

/*!
 * @brief Sends data through bulk OUT endpoint.
 *
 * @param classHandle   The class handle.
 * @param buffer        The data buffer.
 * @param bufferLength  The data length.
 * @param callbackFn    Callback function.
 * @param callbackParam Callback parameter.
 *
 * @retval kStatus_USB_Success        The transfer is started successfully.
 */
usb_status_t USB_HostVendorSpecificSend(usb_host_class_handle classHandle,
                                         uint8_t *buffer,
                                         uint32_t bufferLength,
                                         transfer_callback_t callbackFn,
                                         void *callbackParam);

/*!
 * @brief Receives data through bulk IN endpoint.
 *
 * @param classHandle   The class handle.
 * @param buffer        The data buffer.
 * @param bufferLength  The buffer length.
 * @param callbackFn    Callback function.
 * @param callbackParam Callback parameter.
 *
 * @retval kStatus_USB_Success        The transfer is started successfully.
 */
usb_status_t USB_HostVendorSpecificRecv(usb_host_class_handle classHandle,
                                         uint8_t *buffer,
                                         uint32_t bufferLength,
                                         transfer_callback_t callbackFn,
                                         void *callbackParam);

/*!
 * @brief Cancels the pending transfer.
 *
 * @param classHandle   The class handle.
 * @param endpointAddress The endpoint address.
 *
 * @retval kStatus_USB_Success        The transfer is cancelled successfully.
 */
usb_status_t USB_HostVendorSpecificCancel(usb_host_class_handle classHandle,
                                           uint8_t endpointAddress);

/*!
 * @brief Clears the stall condition on an endpoint.
 *
 * @param classHandle      The class handle.
 * @param endpointAddress  The endpoint address to clear stall.
 *
 * @retval kStatus_USB_Success        The stall is cleared successfully.
 */
usb_status_t USB_HostVendorSpecificClearStall(usb_host_class_handle classHandle,
                                                uint8_t endpointAddress);

#ifdef __cplusplus
}
#endif

#endif /* __USB_HOST_VENDORSPECIFIC_H__ */
