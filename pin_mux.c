/*
 * Copyright 2021-2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "fsl_common.h"
#include "fsl_io_mux.h"
#include "pin_mux.h"

void BOARD_InitBootPins(void)
{
    BOARD_InitPins();
    BOARD_InitQuadSpiFlashPins();
}

void BOARD_InitPins(void)
{
    /* Initialize FC0_USART_DATA functionality on pin GPIO_3, GPIO_2 */
    IO_MUX_SetPinMux(IO_MUX_FC0_USART_DATA);
    /* Initialize FC3_USART_DATA functionality on pin GPIO_26, GPIO_24 */
    IO_MUX_SetPinMux(IO_MUX_FC3_USART_DATA);
}

void BOARD_InitQuadSpiFlashPins(void)
{
    /* Initialize QUAD_SPI_FLASH functionality */
    IO_MUX_SetPinMux(IO_MUX_QUAD_SPI_FLASH);
}
