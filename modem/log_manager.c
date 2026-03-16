/**
 * @file log_manager.c
 * @brief 简单的日志管理系统实现
 */

#include "log_manager.h"
#include "fsl_debug_console.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

/* FreeRTOS支持 */
#include "FreeRTOS.h"
#include "semphr.h"

/* 日志系统状态 */
static log_level_t g_globalLogLevel = LOG_MGR_DEFAULT_LEVEL;
static log_level_t g_moduleLevels[LOG_MODULE_MAX] = {LOG_LEVEL_NONE};
static bool g_moduleEnabled[LOG_MODULE_MAX] = {false};

/* 线程安全保护 - FreeRTOS互斥锁 */
static SemaphoreHandle_t g_logMutex = NULL;
static bool g_logMutexInitialized = false;

/* 模块名称 */
static const char *g_moduleNames[LOG_MODULE_MAX] = {
    "PPP",   /* LOG_MODULE_PPP */
    "USB",   /* LOG_MODULE_USB */
    "AT",    /* LOG_MODULE_AT */
    "MAIN"   /* LOG_MODULE_MAIN */
};

/* 日志级别名称 */
static const char *g_levelNames[LOG_LEVEL_TRACE + 1] = {
    "NONE",
    "ERROR",
    "WARN",
    "INFO",
    "DEBUG",
    "TRACE"
};

void Log_Init(void)
{
    /* 初始化全局日志级别 */
    g_globalLogLevel = LOG_MGR_DEFAULT_LEVEL;

    /* 初始化所有模块 */
    for (int i = 0; i < LOG_MODULE_MAX; i++)
    {
        g_moduleLevels[i] = g_globalLogLevel;
        g_moduleEnabled[i] = true;
    }

    /* 模块特定的默认配置 */
    g_moduleLevels[LOG_MODULE_PPP] = LOG_LEVEL_INFO;  /* PPP: INFO级别 */
    g_moduleLevels[LOG_MODULE_USB] = LOG_LEVEL_DEBUG; /* USB: DEBUG级别 (高频输出) */
    g_moduleLevels[LOG_MODULE_AT]  = LOG_LEVEL_INFO;  /* AT: INFO级别 */
    g_moduleLevels[LOG_MODULE_MAIN] = LOG_LEVEL_INFO; /* MAIN: INFO级别 */

    /* 初始化FreeRTOS互斥锁用于线程安全 */
    g_logMutex = xSemaphoreCreateMutex();
    if (g_logMutex != NULL)
    {
        g_logMutexInitialized = true;
    }

    PRINTF("\r\n");
    PRINTF("========================================\r\n");
    PRINTF("Log Manager Initialized\r\n");
    PRINTF("Global Level: %s\r\n", g_levelNames[g_globalLogLevel]);
    PRINTF("Thread Safety: %s\r\n", g_logMutexInitialized ? "ENABLED" : "DISABLED");
    PRINTF("========================================\r\n");
    PRINTF("Module Levels:\r\n");
    for (int i = 0; i < LOG_MODULE_MAX; i++)
    {
        PRINTF("  %-8s: %s %s\r\n", g_moduleNames[i], g_levelNames[g_moduleLevels[i]],
               g_moduleEnabled[i] ? "[ENABLED]" : "[DISABLED]");
    }
    PRINTF("========================================\r\n\r\n");
}

void Log_SetLevel(log_level_t level)
{
    if (level > LOG_LEVEL_TRACE)
    {
        level = LOG_LEVEL_TRACE;
    }
    g_globalLogLevel = level;

    /* 更新所有启用的模块级别 */
    for (int i = 0; i < LOG_MODULE_MAX; i++)
    {
        if (g_moduleEnabled[i])
        {
            g_moduleLevels[i] = level;
        }
    }
}

log_level_t Log_GetLevel(void)
{
    return g_globalLogLevel;
}

void Log_SetModuleLevel(log_module_t module, log_level_t level)
{
    if (module >= LOG_MODULE_MAX)
    {
        return;
    }
    if (level > LOG_LEVEL_TRACE)
    {
        level = LOG_LEVEL_TRACE;
    }
    g_moduleLevels[module] = level;
}

log_level_t Log_GetModuleLevel(log_module_t module)
{
    if (module >= LOG_MODULE_MAX)
    {
        return LOG_LEVEL_NONE;
    }
    return g_moduleLevels[module];
}

void Log_SetModuleEnable(log_module_t module, bool enable)
{
    if (module >= LOG_MODULE_MAX)
    {
        return;
    }
    g_moduleEnabled[module] = enable;
}

bool Log_IsModuleEnabled(log_module_t module)
{
    if (module >= LOG_MODULE_MAX)
    {
        return false;
    }
    return g_moduleEnabled[module];
}

void Log_Output(log_module_t module, log_level_t level, const char *fmt, ...)
{
    char buffer[LOG_MGR_BUFFER_SIZE];
    va_list args;

    if (module >= LOG_MODULE_MAX)
    {
        return;
    }

    /* 检查模块级别 */
    if (level > g_moduleLevels[module])
    {
        return;
    }

    /* 格式化输出 */
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    /* 线程安全保护 - 使用互斥锁 */
    if (g_logMutexInitialized)
    {
        if (xSemaphoreTake(g_logMutex, portMAX_DELAY) == pdTRUE)
        {
            PRINTF("%s", buffer);
            xSemaphoreGive(g_logMutex);
        }
    }
    else
    {
        /* 如果互斥锁未初始化，直接输出（不安全） */
        PRINTF("%s", buffer);
    }
}