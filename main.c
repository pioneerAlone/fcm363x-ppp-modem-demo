/** @file main.c
 *
 *  @brief PPP Modem Demo for FCM363X + EG800AK
 *
 *  Copyright 2025 Quectel
 *  All rights reserved.
 *
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include "board.h"
#include "fsl_debug_console.h"
#include "ql_os.h"
#include "FreeRTOS.h"
#include "task.h"
#include "usb_host_handler.h"
#include "modem_manager.h"
#include "log_manager.h"
#include "log_config.h"
#include "lwip/tcpip.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*! @brief Main task stack size */
#define MAIN_TASK_STACK_SIZE    4096

/*! @brief Main task priority */
#define MAIN_TASK_PRIORITY      (2)

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

extern void BOARD_InitHardware(void);

/*******************************************************************************
 * Code
 ******************************************************************************/

static void printBanner(void)
{
    PRINTF("\r\n");
    PRINTF("========================================\r\n");
    PRINTF("  Quectel PPP Modem Demo\r\n");
    PRINTF("  Module: %s\r\n", CONFIG_MOD_NAME);
    PRINTF("  Target: FCM363X + EG800AK\r\n");
    PRINTF("  Build:  %s %s\r\n", __DATE__, __TIME__);
    PRINTF("========================================\r\n");
    PRINTF("  Current Stage: Stage 2 - AT Command Test\r\n");
    PRINTF("========================================\r\n");
    PRINTF("\r\n");
    PRINTF("  This test will verify AT communication:\r\n");
    PRINTF("  1. AT command response\r\n");
    PRINTF("  2. Modem identification\r\n");
    PRINTF("  3. SIM card status\r\n");
    PRINTF("  4. Signal quality\r\n");
    PRINTF("  5. Network registration\r\n");
    PRINTF("\r\n");
    PRINTF("  Please connect EG800AK modem via USB...\r\n");
    PRINTF("\r\n");
}

/**
 * @brief Main application task.
 *
 * Handles modem state machine and network events.
 */
static void main_task(void *param)
{
    (void)param;

    /* Initialize log manager (after FreeRTOS scheduler started) */
    Log_Init();

    /* 应用日志配置 - 设置各个模块的日志级别 */
    Log_ApplyConfig();

    /* Initialize LwIP TCP/IP stack */
    PRINTF("[Init] Initializing LwIP TCP/IP stack...\r\n");
    tcpip_init(NULL, NULL);
    PRINTF("[Init] LwIP initialized\r\n");

    /* Initialize USB Host */
    PRINTF("[Init] Initializing USB Host...\r\n");
    if (USB_HostHandler_Init() != kStatus_USB_Success)
    {
        PRINTF("[Error] USB Host initialization failed\r\n");
        while (1)
        {
            ql_os_task_sleep_ms(1000);
        }
    }

    PRINTF("[Init] Waiting for EG800K modem...\r\n");
    PRINTF("\r\n");

    /* Main loop - process modem state machine */
    while (1)
    {
        Modem_Manager_Process();
        ql_os_task_sleep_ms(100);
    }
}

/**
 * @brief Main entry point.
 */
int main(void)
{
    /* Initialize hardware */
    BOARD_InitHardware();

    printBanner();

    /* Create main task */
    ql_task_t mainTaskHandle = NULL;
    if (ql_os_task_create(&mainTaskHandle, MAIN_TASK_STACK_SIZE, MAIN_TASK_PRIORITY,
                         "main_task", main_task, NULL) != QL_OS_OK)
    {
        PRINTF("[Error] Failed to create main task\r\n");
        while (1);
    }

    /* Start the scheduler */
    ql_os_scheduler_start();

    /* Should never reach here */
    while (1);

    return 0;
}

/*******************************************************************************
 * FreeRTOS Hooks
 ******************************************************************************/

void vApplicationIdleHook(void)
{
    /* Can be used for low power mode */
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char * pcTaskName)
{
    PRINTF("ERROR: Stack overflow on task %s\r\n", pcTaskName);
    portDISABLE_INTERRUPTS();
    for (;;);
}

#ifndef __GNUC__
void __assert_func(const char *file, int line, const char *func, const char *failedExpr)
{
    PRINTF("ASSERT: %s at %s:%d\r\n", failedExpr, file, line);
    for (;;)
    {
        __BKPT(0);
    }
}
#endif
