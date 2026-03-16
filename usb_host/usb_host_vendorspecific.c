/*
 * Copyright 2025 NXP
 * Copyright 2025 Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#define LOG_ENABLE 1
#include "usb_host_config.h"
#include "usb_host_vendorspecific.h"
#include "usb_host_devices.h"
#include "usb_spec.h"
#include "fsl_os_abstraction.h"
#include "fsl_debug_console.h"
#include "log_manager.h"
#include "ql_os.h"

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

static void USB_HostVendorSpecificBulkInCallback(void *param, usb_host_transfer_t *transfer, usb_status_t status);
static void USB_HostVendorSpecificBulkOutCallback(void *param, usb_host_transfer_t *transfer, usb_status_t status);

/*******************************************************************************
 * Code
 ******************************************************************************/

static void USB_HostVendorSpecificBulkInCallback(void *param, usb_host_transfer_t *transfer, usb_status_t status)
{
    usb_host_vendorspecific_instance_t *instance = (usb_host_vendorspecific_instance_t *)param;

    /* USB BulkIn logging - DEBUG level (can be disabled for performance) */
    LOGD_USB("BulkIn: status=0x%X, len=%d, ep=0x%02X\r\n",
           status, transfer->transferSofar, instance->inEndpoint);

    if (instance->inCallbackFn != NULL)
    {
        instance->inCallbackFn(instance->inCallbackParam, transfer->transferBuffer,
                               transfer->transferSofar, status);
    }
    USB_HostFreeTransfer(instance->hostHandle, transfer);
}

static void USB_HostVendorSpecificBulkOutCallback(void *param, usb_host_transfer_t *transfer, usb_status_t status)
{
    usb_host_vendorspecific_instance_t *instance = (usb_host_vendorspecific_instance_t *)param;

    /* USB BulkOut logging - DEBUG level (can be disabled for performance) */
    LOGD_USB("BulkOut: status=0x%X, len=%d, ep=0x%02X\r\n",
           status, transfer->transferSofar, instance->outEndpoint);

    if (instance->outCallbackFn != NULL)
    {
        instance->outCallbackFn(instance->outCallbackParam, transfer->transferBuffer,
                                transfer->transferSofar, status);
    }
    USB_HostFreeTransfer(instance->hostHandle, transfer);
}

usb_status_t USB_HostVendorSpecificInit(usb_device_handle deviceHandle,
                                         usb_host_class_handle *classHandle)
{
    usb_host_vendorspecific_instance_t *instance;
    usb_host_device_instance_t *deviceInstance = (usb_host_device_instance_t *)deviceHandle;

    instance = (usb_host_vendorspecific_instance_t *)OSA_MemoryAllocate(
        sizeof(usb_host_vendorspecific_instance_t));

    if (instance == NULL)
    {
        return kStatus_USB_AllocFail;
    }

    instance->deviceHandle = deviceHandle;
    instance->hostHandle = deviceInstance->hostHandle;
    instance->controlPipe = deviceInstance->controlPipe;
    instance->inPipe = NULL;
    instance->outPipe = NULL;
    instance->inCallbackFn = NULL;
    instance->outCallbackFn = NULL;
    instance->controlTransfer = NULL;

    *classHandle = (usb_host_class_handle)instance;
    return kStatus_USB_Success;
}

usb_status_t USB_HostVendorSpecificDeinit(usb_host_class_handle classHandle)
{
    usb_host_vendorspecific_instance_t *instance = (usb_host_vendorspecific_instance_t *)classHandle;

    if (instance == NULL)
    {
        return kStatus_USB_Success;
    }

    /* Close pipes */
    if (instance->inPipe != NULL)
    {
        USB_HostCancelTransfer(instance->hostHandle, instance->inPipe, NULL);
        USB_HostClosePipe(instance->hostHandle, instance->inPipe);
        instance->inPipe = NULL;
    }

    if (instance->outPipe != NULL)
    {
        USB_HostCancelTransfer(instance->hostHandle, instance->outPipe, NULL);
        USB_HostClosePipe(instance->hostHandle, instance->outPipe);
        instance->outPipe = NULL;
    }

    OSA_MemoryFree(instance);
    return kStatus_USB_Success;
}

usb_status_t USB_HostVendorSpecificSetInterface(usb_host_class_handle classHandle,
                                                 usb_host_interface_handle interfaceHandle,
                                                 uint8_t alternateSetting,
                                                 host_inner_transfer_callback_t callbackFn,
                                                 void *callbackParam)
{
    usb_status_t status;
    usb_host_vendorspecific_instance_t *instance = (usb_host_vendorspecific_instance_t *)classHandle;
    usb_host_interface_t *interface = (usb_host_interface_t *)interfaceHandle;
    usb_descriptor_endpoint_t *epDesc;
    usb_host_pipe_init_t pipeInit;
    uint8_t epIndex;

    if ((instance == NULL) || (interface == NULL))
    {
        return kStatus_USB_InvalidHandle;
    }

    instance->interfaceHandle = interfaceHandle;
    instance->interfaceNumber = interface->interfaceDesc->bInterfaceNumber;

    LOGD_USB("SetInterface: Interface %d, %d endpoints",
           instance->interfaceNumber, interface->interfaceDesc->bNumEndpoints);

    /* Parse endpoints */
    for (epIndex = 0; epIndex < interface->interfaceDesc->bNumEndpoints; epIndex++)
    {
        epDesc = interface->epList[epIndex].epDesc;

        LOGD_USB("  EP[%d]: Addr=0x%02X, Attr=0x%02X, MaxPacket=%d",
               epIndex, epDesc->bEndpointAddress, epDesc->bmAttributes,
               USB_SHORT_FROM_LITTLE_ENDIAN_ADDRESS(epDesc->wMaxPacketSize));

        if ((epDesc->bmAttributes & USB_DESCRIPTOR_ENDPOINT_ATTRIBUTE_TYPE_MASK) ==
            USB_ENDPOINT_BULK)
        {
            if (epDesc->bEndpointAddress & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_MASK)
            {
                /* Bulk IN endpoint */
                instance->inEndpoint = epDesc->bEndpointAddress;
                instance->bulkInPacketSize = USB_SHORT_FROM_LITTLE_ENDIAN_ADDRESS(epDesc->wMaxPacketSize);

                LOGD_USB("    -> Bulk IN, EP=0x%02X, MaxPacket=%d",
                       instance->inEndpoint, instance->bulkInPacketSize);

                pipeInit.devInstance = instance->deviceHandle;
                pipeInit.pipeType = USB_ENDPOINT_BULK;
                pipeInit.direction = USB_IN;
                pipeInit.endpointAddress = epDesc->bEndpointAddress;
                pipeInit.interval = 0;
                pipeInit.maxPacketSize = instance->bulkInPacketSize;
                pipeInit.numberPerUframe = 0;

                status = USB_HostOpenPipe(instance->hostHandle, &instance->inPipe, &pipeInit);
                if (status != kStatus_USB_Success)
                {
                    LOGE_USB("OpenPipe IN failed (0x%X)", status);
                    return status;
                }
                LOGD_USB("    -> IN Pipe opened OK");
            }
            else
            {
                /* Bulk OUT endpoint */
                instance->outEndpoint = epDesc->bEndpointAddress;
                instance->bulkOutPacketSize = USB_SHORT_FROM_LITTLE_ENDIAN_ADDRESS(epDesc->wMaxPacketSize);

                LOGD_USB("    -> Bulk OUT, EP=0x%02X, MaxPacket=%d",
                       instance->outEndpoint, instance->bulkOutPacketSize);

                pipeInit.devInstance = instance->deviceHandle;
                pipeInit.pipeType = USB_ENDPOINT_BULK;
                pipeInit.direction = USB_OUT;
                pipeInit.endpointAddress = epDesc->bEndpointAddress;
                pipeInit.interval = 0;
                pipeInit.maxPacketSize = instance->bulkOutPacketSize;
                pipeInit.numberPerUframe = 0;

                status = USB_HostOpenPipe(instance->hostHandle, &instance->outPipe, &pipeInit);
                if (status != kStatus_USB_Success)
                {
                    LOGE_USB("OpenPipe OUT failed (0x%X)", status);
                    return status;
                }
                LOGD_USB("    -> OUT Pipe opened OK");
            }
        }
    }

    /* Store callback for later use */
    instance->setInterfaceCallback = callbackFn;
    instance->setInterfaceCallbackParam = callbackParam;

    /* Call callback to notify success - this is synchronous for our case */
    LOGD_USB("SetInterface complete, calling callback...");
    if (callbackFn != NULL)
    {
        callbackFn(callbackParam, NULL, kStatus_USB_Success);
    }

    return kStatus_USB_Success;
}

usb_status_t USB_HostVendorSpecificSend(usb_host_class_handle classHandle,
                                         uint8_t *buffer,
                                         uint32_t bufferLength,
                                         transfer_callback_t callbackFn,
                                         void *callbackParam)
{
    usb_status_t status;
    usb_host_transfer_t *transfer;
    usb_host_vendorspecific_instance_t *instance = (usb_host_vendorspecific_instance_t *)classHandle;

    if (instance == NULL)
    {
        LOGE_USB("Send: instance is NULL");
        return kStatus_USB_InvalidHandle;
    }

    if (instance->outPipe == NULL)
    {
        LOGE_USB("Send: outPipe is NULL");
        return kStatus_USB_Error;
    }

    LOGD_USB("Send: ep=0x%02X, len=%d, outPipe=%p, ifNum=%d", 
           instance->outEndpoint, bufferLength, instance->outPipe, instance->interfaceNumber);
    
    /* Hex dump first 32 bytes of TX data for PPP debugging */
    if (bufferLength > 0 && buffer != NULL)
    {
        LOGD_USB("TX Data (%u bytes):", bufferLength);
    }

    status = USB_HostMallocTransfer(instance->hostHandle, &transfer);
    if (status != kStatus_USB_Success)
    {
        LOGE_USB("Send: MallocTransfer failed 0x%X", status);
        return status;
    }

    instance->outCallbackFn = callbackFn;
    instance->outCallbackParam = callbackParam;

    transfer->transferBuffer = buffer;
    transfer->transferLength = bufferLength;
    transfer->callbackFn = USB_HostVendorSpecificBulkOutCallback;
    transfer->callbackParam = instance;

    status = USB_HostSend(instance->hostHandle, instance->outPipe, transfer);
    if (status != kStatus_USB_Success)
    {
        LOGE_USB("Send: USB_HostSend failed 0x%X", status);
        USB_HostFreeTransfer(instance->hostHandle, transfer);
    }
    else
    {
        LOGD_USB("Send: USB_HostSend OK");
    }

    return status;
}

usb_status_t USB_HostVendorSpecificRecv(usb_host_class_handle classHandle,
                                         uint8_t *buffer,
                                         uint32_t bufferLength,
                                         transfer_callback_t callbackFn,
                                         void *callbackParam)
{
    usb_status_t status;
    usb_host_transfer_t *transfer;
    usb_host_vendorspecific_instance_t *instance = (usb_host_vendorspecific_instance_t *)classHandle;

    if (instance == NULL)
    {
        LOGE_USB("Recv: instance is NULL");
        return kStatus_USB_InvalidHandle;
    }

    if (instance->inPipe == NULL)
    {
        LOGE_USB("Recv: inPipe is NULL");
        return kStatus_USB_Error;
    }

    LOGD_USB("Recv: ep=0x%02X, inPipe=%p, len=%d, ifNum=%d", 
           instance->inEndpoint, instance->inPipe, bufferLength, instance->interfaceNumber);

    status = USB_HostMallocTransfer(instance->hostHandle, &transfer);
    if (status != kStatus_USB_Success)
    {
        LOGE_USB("Recv: MallocTransfer failed 0x%X", status);
        return status;
    }

    instance->inCallbackFn = callbackFn;
    instance->inCallbackParam = callbackParam;

    transfer->transferBuffer = buffer;
    transfer->transferLength = bufferLength;
    transfer->callbackFn = USB_HostVendorSpecificBulkInCallback;
    transfer->callbackParam = instance;

    status = USB_HostRecv(instance->hostHandle, instance->inPipe, transfer);
    if (status != kStatus_USB_Success)
    {
        LOGE_USB("Recv: USB_HostRecv failed 0x%X", status);
        USB_HostFreeTransfer(instance->hostHandle, transfer);
    }
    else
    {
        LOGD_USB("Recv: USB_HostRecv OK, waiting for callback...");
    }

    return status;
}

usb_status_t USB_HostVendorSpecificCancel(usb_host_class_handle classHandle,
                                           uint8_t endpointAddress)
{
    usb_host_vendorspecific_instance_t *instance = (usb_host_vendorspecific_instance_t *)classHandle;

    if (instance == NULL)
    {
        return kStatus_USB_InvalidHandle;
    }

    LOGD_USB("Cancel: endpoint=0x%02X, inPipe=%p, outPipe=%p", 
           endpointAddress, instance->inPipe, instance->outPipe);

    if ((endpointAddress & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_MASK) &&
        (instance->inPipe != NULL))
    {
        LOGD_USB("Cancel: calling USB_HostCancelTransfer for IN pipe");
        return USB_HostCancelTransfer(instance->hostHandle, instance->inPipe, NULL);
    }
    else if (instance->outPipe != NULL)
    {
        LOGD_USB("Cancel: calling USB_HostCancelTransfer for OUT pipe");
        return USB_HostCancelTransfer(instance->hostHandle, instance->outPipe, NULL);
    }

    return kStatus_USB_Success;
}

usb_status_t USB_HostVendorSpecificClearStall(usb_host_class_handle classHandle,
                                                uint8_t endpointAddress)
{
    usb_host_vendorspecific_instance_t *instance = (usb_host_vendorspecific_instance_t *)classHandle;
    usb_status_t status;
    usb_host_transfer_t *transfer;
    uint8_t direction;

    if (instance == NULL)
    {
        return kStatus_USB_InvalidHandle;
    }

    direction = endpointAddress & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_MASK;
    LOGD_USB("ClearStall: endpoint=0x%02X, direction=%s", 
           endpointAddress, (direction == USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN) ? "IN" : "OUT");

    /* Check if pipe exists for this endpoint */
    if ((direction == USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN) && (instance->inPipe == NULL))
    {
        LOGD_USB("ClearStall: IN pipe not initialized");
        return kStatus_USB_Error;
    }
    else if ((direction == USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_OUT) && (instance->outPipe == NULL))
    {
        LOGD_USB("ClearStall: OUT pipe not initialized");
        return kStatus_USB_Error;
    }

    /* Note: Do NOT cancel pending transfers here - it causes RX to receive
     * kStatus_USB_Canceled (0xE) which breaks the PPP connection.
     * The Clear Feature request will automatically reset the endpoint toggle. */

    /* Allocate a transfer for the control request */
    status = USB_HostMallocTransfer(instance->hostHandle, &transfer);
    if (status != kStatus_USB_Success)
    {
        LOGD_USB("ClearStall: allocate transfer failed (0x%X)", status);
        return status;
    }

    /* Initialize transfer for CLEAR_FEATURE control request */
    transfer->callbackFn                 = NULL;
    transfer->callbackParam              = instance;
    transfer->transferBuffer             = NULL;
    transfer->transferLength             = 0;
    transfer->setupPacket->bRequest      = USB_REQUEST_STANDARD_CLEAR_FEATURE;
    transfer->setupPacket->bmRequestType = USB_REQUEST_TYPE_RECIPIENT_ENDPOINT;
    transfer->setupPacket->wValue        = USB_SHORT_TO_LITTLE_ENDIAN(USB_REQUEST_STANDARD_FEATURE_SELECTOR_ENDPOINT_HALT);
    transfer->setupPacket->wIndex        = USB_SHORT_TO_LITTLE_ENDIAN(endpointAddress);
    transfer->setupPacket->wLength       = 0;

    LOGD_USB("ClearStall: sending CLEAR_FEATURE for endpoint 0x%02X", endpointAddress);

    status = USB_HostSendSetup(instance->hostHandle, instance->controlPipe, transfer);

    if (status != kStatus_USB_Success)
    {
        LOGD_USB("ClearStall: USB_HostSendSetup failed (0x%X)", status);
        (void)USB_HostFreeTransfer(instance->hostHandle, transfer);
        return status;
    }

    /* Wait for the control transfer to complete (synchronous wait) */
    /* In practice, this should be done asynchronously with a callback */
    ql_os_task_sleep_ms(50);

    /* Free the transfer */
    (void)USB_HostFreeTransfer(instance->hostHandle, transfer);

    LOGD_USB("ClearStall: completed for endpoint 0x%02X", endpointAddress);

    return kStatus_USB_Success;
}