/*
 * Copyright 2025 NXP, Quectel
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _USB_HOST_CONFIG_H_
#define _USB_HOST_CONFIG_H_

/* USB Host Controller Configuration */
#define USB_HOST_CONFIG_KHCI     0
#define USB_HOST_CONFIG_EHCI     1
#define USB_HOST_CONFIG_OHCI     0
#define USB_HOST_CONFIG_IP3516HS 0

#define USB_HOST_CONFIG_MAX_HOST (USB_HOST_CONFIG_KHCI + USB_HOST_CONFIG_EHCI + USB_HOST_CONFIG_OHCI + USB_HOST_CONFIG_IP3516HS)

/* EHCI Configuration */
#define USB_HOST_CONFIG_EHCI_FRAME_LIST_SIZE 1024
#define USB_HOST_CONFIG_EHCI_MAX_QH          16
#define USB_HOST_CONFIG_EHCI_MAX_QTD         32
#define USB_HOST_CONFIG_EHCI_MAX_ITD         0
#define USB_HOST_CONFIG_EHCI_MAX_SITD        0

/* USB Host Class Support */
#define USB_HOST_CONFIG_AUDIO   0
#define USB_HOST_CONFIG_CDC     0
#define USB_HOST_CONFIG_CDC_ECM 0
#define USB_HOST_CONFIG_CDC_RNDIS 0
#define USB_HOST_CONFIG_HID     0
#define USB_HOST_CONFIG_PRINTER 0
#define USB_HOST_CONFIG_MSD     0
#define USB_HOST_CONFIG_HUB     0
#define USB_HOST_CONFIG_VIDEO   0
#define USB_HOST_CONFIG_PHDC    0
#define USB_HOST_CONFIG_VENDORSPECIFIC 1

/* USB Host Power Configuration */
#define USB_HOST_CONFIG_MAX_POWER 250

/* USB Host Resource Configuration */
#define USB_HOST_CONFIG_MAX_PIPES                 32
#define USB_HOST_CONFIG_MAX_TRANSFERS             32
#define USB_HOST_CONFIG_CONFIGURATION_MAX_INTERFACE 8
#define USB_HOST_CONFIG_INTERFACE_MAX_EP          6

/* USB Host Enumeration Configuration */
#define USB_HOST_CONFIG_ENUMERATION_MAX_RETRIES       3
#define USB_HOST_CONFIG_ENUMERATION_MAX_STALL_RETRIES 1
#define USB_HOST_CONFIG_MAX_NAK                       3000

/* USB Host Low Power Mode Configuration */
/* Keep enabled so event enums are available, but handle events gracefully */
#define USB_HOST_CONFIG_LOW_POWER_MODE 1

#endif /* _USB_HOST_CONFIG_H_ */
