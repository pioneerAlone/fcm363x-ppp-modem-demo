/*
 * Copyright 2024-2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _CLOCK_CONFIG_H_
#define _CLOCK_CONFIG_H_

#include "fsl_common.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*******************************************************************************
 ************************ BOARD_InitBootClocks function ************************
 ******************************************************************************/

#if defined(__cplusplus)
extern "C" {
#endif

void BOARD_InitBootClocks(void);

#if defined(__cplusplus)
}
#endif

/*******************************************************************************
 ********************** Configuration BOARD_BootClockRUN ***********************
 ******************************************************************************/

/* Clock outputs (values are in Hz): */
#define BOARD_BOOTCLOCKRUN_HCLK                       260000000UL

extern const clock_avpll_config_t avpllConfig_BOARD_BootClockRUN;
extern void BOARD_ClockPreConfig(void);
extern void BOARD_ClockPostConfig(void);

#if defined(__cplusplus)
extern "C" {
#endif

void BOARD_BootClockRUN(void);

#if defined(__cplusplus)
}
#endif

#endif /* _CLOCK_CONFIG_H_ */
