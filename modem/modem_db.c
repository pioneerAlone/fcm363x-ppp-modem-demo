/**
 * @file modem_db.c
 *
 * @brief Modem configuration database implementation
 *
 * Copyright 2025 Quectel
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modem_db.h"
#include "fsl_debug_console.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#define USB_ENDPOINT_OUT(dir)  (dir)
#define USB_ENDPOINT_IN(dir)   (dir | 0x80)

#define USB_TRANSFER_CONTROL   0
#define USB_TRANSFER_ISO       1
#define USB_TRANSFER_BULK      2
#define USB_TRANSFER_INTERRUPT 3

/*******************************************************************************
 * Local Variables
 ******************************************************************************/

/* EG800AK Configuration (Interface 4 for PPP) */
/* Reference: Quectel_ECx00x&EG800AK&EG800K&EG810M&EG91xN&EG915K&EG950A_Series_USB_Descriptor_Introduction_V1.4.pdf Section 3.3.5 */
static const modem_config_t g_modem_eg800ak = {
    .name = "EG800AK",
    .type = MODEM_TYPE_EG800AK,
    .vid = 0x2C7C,
    .pid = 0x6002,
    .bcd_device = 0x0318,
    .ppp_interface = {
        .interface_number = 4,
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {USB_ENDPOINT_IN(8), 1, USB_TRANSFER_INTERRUPT, 64, 16},   /* EP 0x88 - Interrupt */
            {USB_ENDPOINT_IN(1), 1, USB_TRANSFER_BULK, 512, 0},       /* EP 0x81 - Bulk IN */
            {USB_ENDPOINT_OUT(10), 0, USB_TRANSFER_BULK, 512, 0}       /* EP 0x0A - Bulk OUT */
        }
    },
    .at_interface = {
        .interface_number = 3,
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {USB_ENDPOINT_IN(9), 1, USB_TRANSFER_INTERRUPT, 64, 16},   /* EP 0x89 - Interrupt */
            {USB_ENDPOINT_IN(6), 1, USB_TRANSFER_BULK, 512, 0},       /* EP 0x86 - Bulk IN */
            {USB_ENDPOINT_OUT(15), 0, USB_TRANSFER_BULK, 512, 0}      /* EP 0x0F - Bulk OUT */
        }
    },
    .has_at_interface = true
};

/* EG915Q/EG916Q Configuration (ECM mode - Interface 3 for PPP) */
/* Reference: Quectel_EG800Q&EG91xQ_Series_USB_Descriptor_Introduction_V1.0.pdf Section 3.1.3.4 */
static const modem_config_t g_modem_eg915q = {
    .name = "EG915Q/EG916Q",
    .type = MODEM_TYPE_EG915Q,
    .vid = 0x2C7C,
    .pid = 0x6007,
    .bcd_device = 0x0200,
    .ppp_interface = {
        .interface_number = 3,
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {USB_ENDPOINT_IN(6), 1, USB_TRANSFER_INTERRUPT, 16, 9},   /* EP 0x86 - Interrupt */
            {USB_ENDPOINT_IN(7), 1, USB_TRANSFER_BULK, 512, 0},       /* EP 0x87 - Bulk IN */
            {USB_ENDPOINT_OUT(4), 0, USB_TRANSFER_BULK, 512, 0}       /* EP 0x04 - Bulk OUT */
        }
    },
    .at_interface = {
        .interface_number = 2,
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {USB_ENDPOINT_IN(4), 1, USB_TRANSFER_INTERRUPT, 16, 9},   /* EP 0x84 - Interrupt */
            {USB_ENDPOINT_IN(5), 1, USB_TRANSFER_BULK, 512, 0},       /* EP 0x85 - Bulk IN */
            {USB_ENDPOINT_OUT(3), 0, USB_TRANSFER_BULK, 512, 0}       /* EP 0x03 - Bulk OUT */
        }
    },
    .has_at_interface = true
};

/* EC600M Configuration */
static const modem_config_t g_modem_ec600m = {
    .name = "EC600M",
    .type = MODEM_TYPE_EC600M,
    .vid = 0x2C7C,
    .pid = 0x6002,
    .bcd_device = 0x0318,
    .ppp_interface = {
        .interface_number = 4,  /* Placeholder - need actual config */
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {0x88, 1, USB_TRANSFER_INTERRUPT, 64, 16},
            {0x81, 1, USB_TRANSFER_BULK, 512, 0},
            {0x0A, 0, USB_TRANSFER_BULK, 512, 0}
        }
    },
    .at_interface = {
        .interface_number = 3,  /* Placeholder - need actual config */
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {0x89, 1, USB_TRANSFER_INTERRUPT, 64, 16},
            {0x86, 1, USB_TRANSFER_BULK, 512, 0},
            {0x0F, 0, USB_TRANSFER_BULK, 512, 0}
        }
    },
    .has_at_interface = true
};

/* EC800K Configuration */
static const modem_config_t g_modem_ec800k = {
    .name = "EC800K",
    .type = MODEM_TYPE_EC800K,
    .vid = 0x2C7C,
    .pid = 0x6002,
    .bcd_device = 0x0318,
    .ppp_interface = {
        .interface_number = 4,  /* Placeholder - need actual config */
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {0x88, 1, USB_TRANSFER_INTERRUPT, 64, 16},
            {0x81, 1, USB_TRANSFER_BULK, 512, 0},
            {0x0A, 0, USB_TRANSFER_BULK, 512, 0}
        }
    },
    .at_interface = {
        .interface_number = 3,  /* Placeholder - need actual config */
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {0x89, 1, USB_TRANSFER_INTERRUPT, 64, 16},
            {0x86, 1, USB_TRANSFER_BULK, 512, 0},
            {0x0F, 0, USB_TRANSFER_BULK, 512, 0}
        }
    },
    .has_at_interface = true
};

/* EG810M Configuration */
static const modem_config_t g_modem_eg810m = {
    .name = "EG810M",
    .type = MODEM_TYPE_EG810M,
    .vid = 0x2C7C,
    .pid = 0x6002,
    .bcd_device = 0x0318,
    .ppp_interface = {
        .interface_number = 4,  /* Placeholder - need actual config */
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {0x88, 1, USB_TRANSFER_INTERRUPT, 64, 16},
            {0x81, 1, USB_TRANSFER_BULK, 512, 0},
            {0x0A, 0, USB_TRANSFER_BULK, 512, 0}
        }
    },
    .at_interface = {
        .interface_number = 3,  /* Placeholder - need actual config */
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {0x89, 1, USB_TRANSFER_INTERRUPT, 64, 16},
            {0x86, 1, USB_TRANSFER_BULK, 512, 0},
            {0x0F, 0, USB_TRANSFER_BULK, 512, 0}
        }
    },
    .has_at_interface = true
};

/* EG915K Configuration */
static const modem_config_t g_modem_eg915k = {
    .name = "EG915K",
    .type = MODEM_TYPE_EG915K,
    .vid = 0x2C7C,
    .pid = 0x6002,
    .bcd_device = 0x0318,
    .ppp_interface = {
        .interface_number = 4,  /* Placeholder - need actual config */
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {0x88, 1, USB_TRANSFER_INTERRUPT, 64, 16},
            {0x81, 1, USB_TRANSFER_BULK, 512, 0},
            {0x0A, 0, USB_TRANSFER_BULK, 512, 0}
        }
    },
    .at_interface = {
        .interface_number = 3,  /* Placeholder - need actual config */
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {0x89, 1, USB_TRANSFER_INTERRUPT, 64, 16},
            {0x86, 1, USB_TRANSFER_BULK, 512, 0},
            {0x0F, 0, USB_TRANSFER_BULK, 512, 0}
        }
    },
    .has_at_interface = true
};

/* EG950A Configuration */
static const modem_config_t g_modem_eg950a = {
    .name = "EG950A",
    .type = MODEM_TYPE_EG950A,
    .vid = 0x2C7C,
    .pid = 0x6005,
    .bcd_device = 0x0318,
    .ppp_interface = {
        .interface_number = 4,  /* Placeholder - need actual config */
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {0x88, 1, USB_TRANSFER_INTERRUPT, 64, 16},
            {0x81, 1, USB_TRANSFER_BULK, 512, 0},
            {0x0A, 0, USB_TRANSFER_BULK, 512, 0}
        }
    },
    .at_interface = {
        .interface_number = 3,  /* Placeholder - need actual config */
        .alternate_setting = 0,
        .class_code = 0xFF,
        .subclass_code = 0x00,
        .protocol_code = 0x00,
        .num_endpoints = 3,
        .endpoints = {
            {0x89, 1, USB_TRANSFER_INTERRUPT, 64, 16},
            {0x86, 1, USB_TRANSFER_BULK, 512, 0},
            {0x0F, 0, USB_TRANSFER_BULK, 512, 0}
        }
    },
    .has_at_interface = true
};

/* Modem database table */
static const modem_config_t *g_modem_db[] = {
    &g_modem_eg800ak,
    &g_modem_eg915q,
    &g_modem_ec600m,
    &g_modem_ec800k,
    &g_modem_eg810m,
    &g_modem_eg915k,
    &g_modem_eg950a,
    NULL
};

/*******************************************************************************
 * Code
 ******************************************************************************/

void Modem_DB_Init(void)
{
    /* Initialize modem database */
    /* Currently no initialization needed */
}

modem_type_t Modem_DB_Identify(uint16_t vid, uint16_t pid)
{
    const modem_config_t **p = g_modem_db;

    while (*p != NULL)
    {
        if ((*p)->vid == vid && (*p)->pid == pid)
        {
            return (*p)->type;
        }
        p++;
    }

    return MODEM_TYPE_NONE;
}

const modem_config_t *Modem_DB_GetConfig(modem_type_t type)
{
    const modem_config_t **p = g_modem_db;

    while (*p != NULL)
    {
        if ((*p)->type == type)
        {
            return *p;
        }
        p++;
    }

    return NULL;
}

const modem_interface_config_t *Modem_DB_GetInterfaceConfig(modem_type_t modem_type,
                                                             modem_interface_type_t interface_type)
{
    const modem_config_t *config = Modem_DB_GetConfig(modem_type);

    if (config == NULL)
    {
        return NULL;
    }

    /* Return the appropriate interface configuration */
    switch (interface_type)
    {
        case MODEM_INTERFACE_AT:
            return &config->at_interface;

        case MODEM_INTERFACE_MODEM:
            return &config->ppp_interface;

        default:
            return NULL;
    }
}

const char *Modem_DB_GetName(modem_type_t type)
{
    const modem_config_t *config = Modem_DB_GetConfig(type);

    if (config == NULL)
    {
        return "Unknown";
    }

    return config->name;
}

void Modem_DB_PrintConfig(const modem_config_t *config)
{
    if (config == NULL)
    {
        PRINTF("Modem config is NULL\r\n");
        return;
    }

    PRINTF("\r\n========================================\r\n");
    PRINTF("Modem Configuration: %s\r\n", config->name);
    PRINTF("========================================\r\n");
    PRINTF("VID: 0x%04X, PID: 0x%04X\r\n", config->vid, config->pid);
    PRINTF("Device Version: 0x%04X\r\n", config->bcd_device);
    PRINTF("Has AT Interface: %s\r\n", config->has_at_interface ? "Yes" : "No");
    PRINTF("\r\n");

    /* Print PPP Interface */
    PRINTF("PPP Interface (Interface %d):\r\n", config->ppp_interface.interface_number);
    PRINTF("  Class: 0x%02X, Subclass: 0x%02X, Protocol: 0x%02X\r\n",
           config->ppp_interface.class_code, config->ppp_interface.subclass_code, config->ppp_interface.protocol_code);
    PRINTF("  Endpoints: %d\r\n", config->ppp_interface.num_endpoints);

    for (uint8_t j = 0; j < config->ppp_interface.num_endpoints; j++)
    {
        const modem_endpoint_config_t *ep = &config->ppp_interface.endpoints[j];
        const char *dir_str = ep->direction ? "IN" : "OUT";
        const char *type_str;
        switch (ep->transfer_type)
        {
            case USB_TRANSFER_CONTROL:   type_str = "Control";   break;
            case USB_TRANSFER_ISO:       type_str = "Iso";       break;
            case USB_TRANSFER_BULK:      type_str = "Bulk";      break;
            case USB_TRANSFER_INTERRUPT: type_str = "Interrupt"; break;
            default:                     type_str = "Unknown";   break;
        }
        PRINTF("    EP[%d]: 0x%02X (%s, %s, %d bytes, interval=%d)\r\n",
               j, ep->address, dir_str, type_str, ep->max_packet_size, ep->interval);
    }

    /* Print AT Interface (if available) */
    if (config->has_at_interface)
    {
        PRINTF("\r\n");
        PRINTF("AT Interface (Interface %d):\r\n", config->at_interface.interface_number);
        PRINTF("  Class: 0x%02X, Subclass: 0x%02X, Protocol: 0x%02X\r\n",
               config->at_interface.class_code, config->at_interface.subclass_code, config->at_interface.protocol_code);
        PRINTF("  Endpoints: %d\r\n", config->at_interface.num_endpoints);

        for (uint8_t j = 0; j < config->at_interface.num_endpoints; j++)
        {
            const modem_endpoint_config_t *ep = &config->at_interface.endpoints[j];
            const char *dir_str = ep->direction ? "IN" : "OUT";
            const char *type_str;
            switch (ep->transfer_type)
            {
                case USB_TRANSFER_CONTROL:   type_str = "Control";   break;
                case USB_TRANSFER_ISO:       type_str = "Iso";       break;
                case USB_TRANSFER_BULK:      type_str = "Bulk";      break;
                case USB_TRANSFER_INTERRUPT: type_str = "Interrupt"; break;
                default:                     type_str = "Unknown";   break;
            }
            PRINTF("    EP[%d]: 0x%02X (%s, %s, %d bytes, interval=%d)\r\n",
                   j, ep->address, dir_str, type_str, ep->max_packet_size, ep->interval);
        }
    }

    PRINTF("========================================\r\n");
}
