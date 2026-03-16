/**
 * @file modem_db.h
 *
 * @brief Modem configuration database for multiple modem types
 *
 * Copyright 2025 Quectel
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef MODEM_DB_H
#define MODEM_DB_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/* Modem type enumeration */
typedef enum _modem_type
{
    MODEM_TYPE_NONE = 0,
    MODEM_TYPE_EG800AK,       /* EG800AK series */
    MODEM_TYPE_EG915Q,        /* EG915Q/EG916Q series (ECM mode) */
    MODEM_TYPE_EC600M,        /* EC600M series */
    MODEM_TYPE_EC800K,        /* EC800K series */
    MODEM_TYPE_EG800K,        /* EG800K series */
    MODEM_TYPE_EG810M,        /* EG810M series */
    MODEM_TYPE_EG915K,        /* EG915K series */
    MODEM_TYPE_EG950A,        /* EG950A series */
    MODEM_TYPE_MAX
} modem_type_t;

/* Modem interface type */
typedef enum _modem_interface_type
{
    MODEM_INTERFACE_AT = 0,    /* Dedicated AT command interface (for sending AT commands during PPP data mode) */
    MODEM_INTERFACE_MODEM,     /* Modem/PPP interface - Can be used for AT commands before dialing, then switches to data mode */
    MODEM_INTERFACE_MAX
} modem_interface_type_t;

/* Endpoint configuration */
typedef struct _modem_endpoint_config
{
    uint8_t  address;          /* Endpoint address */
    uint8_t  direction;        /* Direction: 0=OUT, 1=IN */
    uint8_t  transfer_type;    /* Transfer type: 0=Control, 1=Iso, 2=Bulk, 3=Interrupt */
    uint16_t max_packet_size;  /* Maximum packet size */
    uint8_t  interval;         /* Polling interval (for interrupt) */
} modem_endpoint_config_t;

/* Interface configuration */
typedef struct _modem_interface_config
{
    uint8_t                     interface_number;       /* Interface number */
    uint8_t                     alternate_setting;     /* Alternate setting */
    uint8_t                     class_code;            /* Interface class code */
    uint8_t                     subclass_code;         /* Interface subclass code */
    uint8_t                     protocol_code;         /* Interface protocol code */
    uint8_t                     num_endpoints;         /* Number of endpoints */
    modem_endpoint_config_t     endpoints[4];          /* Endpoint configurations */
} modem_interface_config_t;

/* Modem configuration */
typedef struct _modem_config
{
    const char              *name;                  /* Modem name */
    modem_type_t            type;                   /* Modem type */
    uint16_t                vid;                    /* Vendor ID */
    uint16_t                pid;                    /* Product ID */
    uint16_t                bcd_device;             /* Device version */
    modem_interface_config_t ppp_interface;        /* MODEM interface - AT before dialing, data after */
    modem_interface_config_t at_interface;         /* Dedicated AT interface (optional, for AT during PPP) */
    bool                    has_at_interface;       /* Whether dedicated AT interface exists */
} modem_config_t;

/*******************************************************************************
 * API
 ******************************************************************************/

/*!
 * @brief Initialize modem database
 */
void Modem_DB_Init(void);

/*!
 * @brief Identify modem by VID/PID
 *
 * @param vid    Vendor ID
 * @param pid    Product ID
 *
 * @return Modem type, or MODEM_TYPE_NONE if not found
 */
modem_type_t Modem_DB_Identify(uint16_t vid, uint16_t pid);

/*!
 * @brief Get modem configuration by type
 *
 * @param type   Modem type
 *
 * @return Pointer to modem configuration, or NULL if not found
 */
const modem_config_t *Modem_DB_GetConfig(modem_type_t type);

/*!
 * @brief Get interface configuration
 *
 * @param modem_type     Modem type
 * @param interface_type Interface type
 *
 * @return Pointer to interface configuration, or NULL if not found
 */
const modem_interface_config_t *Modem_DB_GetInterfaceConfig(modem_type_t modem_type,
                                                             modem_interface_type_t interface_type);

/*!
 * @brief Get modem name
 *
 * @param type   Modem type
 *
 * @return Modem name string, or "Unknown" if not found
 */
const char *Modem_DB_GetName(modem_type_t type);

/*!
 * @brief Print modem configuration
 *
 * @param config Pointer to modem configuration
 */
void Modem_DB_PrintConfig(const modem_config_t *config);

#ifdef __cplusplus
}
#endif

#endif /* MODEM_DB_H */