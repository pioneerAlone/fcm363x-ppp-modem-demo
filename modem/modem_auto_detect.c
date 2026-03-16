/**
 * @file modem_auto_detect.c
 *
 * @brief Modem auto-detection and configuration implementation
 *
 * Copyright 2025 Quectel
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modem_auto_detect.h"
#include "usb_host_devices.h"
#include "log_manager.h"
#include "fsl_debug_console.h"

/*******************************************************************************
 * Code
 ******************************************************************************/

void Modem_AutoDetect_Init(modem_auto_detect_t *instance)
{
    if (instance == NULL)
    {
        return;
    }

    instance->detected_type = MODEM_TYPE_NONE;
    instance->vid = 0;
    instance->pid = 0;
    instance->bcd_device = 0;
    instance->is_initialized = true;

    /* Initialize modem database */
    Modem_DB_Init();
}

modem_type_t Modem_AutoDetect_FromDevice(modem_auto_detect_t *instance,
                                         usb_device_handle deviceHandle)
{
    usb_host_device_instance_t *deviceInstance;
    usb_descriptor_device_t *deviceDesc;

    if (instance == NULL || deviceHandle == NULL)
    {
        return MODEM_TYPE_NONE;
    }

    deviceInstance = (usb_host_device_instance_t *)deviceHandle;
    deviceDesc = (usb_descriptor_device_t *)deviceInstance->deviceDescriptor;

    if (deviceDesc == NULL)
    {
        LOGE_MAIN("Device descriptor is NULL\r\n");
        return MODEM_TYPE_NONE;
    }

    /* Extract VID/PID from device descriptor */
    instance->vid = USB_SHORT_FROM_LITTLE_ENDIAN_ADDRESS(deviceDesc->idVendor);
    instance->pid = USB_SHORT_FROM_LITTLE_ENDIAN_ADDRESS(deviceDesc->idProduct);
    instance->bcd_device = USB_SHORT_FROM_LITTLE_ENDIAN_ADDRESS(deviceDesc->bcdDevice);

    LOGD_MAIN("USB Device: VID=0x%04X, PID=0x%04X, BCD=0x%04X\r\n",
           instance->vid, instance->pid, instance->bcd_device);

    /* Identify modem type */
    instance->detected_type = Modem_DB_Identify(instance->vid, instance->pid);

    if (instance->detected_type == MODEM_TYPE_NONE)
    {
        LOGW_MAIN("Unknown modem (VID=0x%04X, PID=0x%04X)\r\n",
               instance->vid, instance->pid);
    }
    else
    {
        LOGI_MAIN("Detected: %s\r\n", Modem_DB_GetName(instance->detected_type));
    }

    return instance->detected_type;
}

modem_type_t Modem_AutoDetect_FromVIDPID(modem_auto_detect_t *instance,
                                          uint16_t vid,
                                          uint16_t pid)
{
    if (instance == NULL)
    {
        return MODEM_TYPE_NONE;
    }

    instance->vid = vid;
    instance->pid = pid;
    instance->bcd_device = 0;

    /* Identify modem type */
    instance->detected_type = Modem_DB_Identify(vid, pid);

    return instance->detected_type;
}

const modem_config_t *Modem_AutoDetect_GetConfig(modem_auto_detect_t *instance)
{
    if (instance == NULL || instance->detected_type == MODEM_TYPE_NONE)
    {
        return NULL;
    }

    return Modem_DB_GetConfig(instance->detected_type);
}

const modem_interface_config_t *Modem_AutoDetect_GetPPPInterface(modem_auto_detect_t *instance)
{
    const modem_config_t *config;

    if (instance == NULL || instance->detected_type == MODEM_TYPE_NONE)
    {
        return NULL;
    }

    config = Modem_DB_GetConfig(instance->detected_type);
    if (config == NULL)
    {
        return NULL;
    }

    return Modem_DB_GetInterfaceConfig(instance->detected_type, MODEM_INTERFACE_MODEM);
}

const modem_interface_config_t *Modem_AutoDetect_GetATInterface(modem_auto_detect_t *instance)
{
    const modem_config_t *config;

    if (instance == NULL || instance->detected_type == MODEM_TYPE_NONE)
    {
        return NULL;
    }

    config = Modem_DB_GetConfig(instance->detected_type);
    if (config == NULL)
    {
        return NULL;
    }

    return Modem_DB_GetInterfaceConfig(instance->detected_type, MODEM_INTERFACE_AT);
}

void Modem_AutoDetect_PrintResult(modem_auto_detect_t *instance)
{
    const modem_config_t *config;

    if (instance == NULL)
    {
        PRINTF("[ModemDetect] Instance is NULL\r\n");
        return;
    }

    PRINTF("\r\n========================================\r\n");
    PRINTF("Modem Auto-Detection Result\r\n");
    PRINTF("========================================\r\n");

    if (instance->detected_type == MODEM_TYPE_NONE)
    {
        PRINTF("Status: Not detected\r\n");
        PRINTF("VID: 0x%04X, PID: 0x%04X\r\n", instance->vid, instance->pid);
    }
    else
    {
        config = Modem_DB_GetConfig(instance->detected_type);
        if (config != NULL)
        {
            PRINTF("Status: Detected\r\n");
            PRINTF("Modem: %s\r\n", config->name);
            PRINTF("VID: 0x%04X, PID: 0x%04X\r\n", config->vid, config->pid);
            PRINTF("Device Version: 0x%04X\r\n", config->bcd_device);
            PRINTF("PPP Interface: ");
            const modem_interface_config_t *ppp_iface = Modem_AutoDetect_GetPPPInterface(instance);
            if (ppp_iface != NULL)
            {
                PRINTF("Interface %d (EPs: ", ppp_iface->interface_number);
                for (uint8_t i = 0; i < ppp_iface->num_endpoints; i++)
                {
                    PRINTF("0x%02X ", ppp_iface->endpoints[i].address);
                }
                PRINTF(")\r\n");
            }
            else
            {
                PRINTF("Not configured\r\n");
            }

            PRINTF("AT Interface: ");
            const modem_interface_config_t *at_iface = Modem_AutoDetect_GetATInterface(instance);
            if (at_iface != NULL)
            {
                PRINTF("Interface %d (EPs: ", at_iface->interface_number);
                for (uint8_t i = 0; i < at_iface->num_endpoints; i++)
                {
                    PRINTF("0x%02X ", at_iface->endpoints[i].address);
                }
                PRINTF(")\r\n");
            }
            else
            {
                PRINTF("Not configured\r\n");
            }
        }
    }

    PRINTF("========================================\r\n");
}
