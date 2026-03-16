/**
 * @file log_config.h
 * @brief 日志系统配置 - 简化输出
 */

#ifndef LOG_CONFIG_H
#define LOG_CONFIG_H

#include "log_manager.h"

/* 默认日志级别配置 */
#define LOG_CONFIG_DEFAULT_LEVEL     LOG_LEVEL_INFO  /* 全局默认级别 */

/* 模块特定日志级别 */
#define LOG_CONFIG_PPP_LEVEL         LOG_LEVEL_INFO  /* PPP: DEBUG级别 (默认较高，可调试PPP) */
#define LOG_CONFIG_USB_LEVEL         LOG_LEVEL_ERROR  /* USB: ERROR级别 (默认最低，只显示错误) */
#define LOG_CONFIG_AT_LEVEL          LOG_LEVEL_INFO   /* AT: INFO级别 */
#define LOG_CONFIG_MAIN_LEVEL        LOG_LEVEL_INFO   /* MAIN: INFO级别 */

/* 推荐的简洁配置（最少输出） */
#define LOG_CONFIG_CLEAN_LEVEL       LOG_LEVEL_ERROR  /* 全局ERROR级别 */
#define LOG_CONFIG_CLEAN_PPP         LOG_LEVEL_INFO   /* PPP: INFO级别 */
#define LOG_CONFIG_CLEAN_USB         LOG_LEVEL_ERROR  /* USB: ERROR级别 */
#define LOG_CONFIG_CLEAN_AT          LOG_LEVEL_ERROR  /* AT: ERROR级别 */

/* 推荐的调试配置（完整输出） */
#define LOG_CONFIG_DEBUG_LEVEL       LOG_LEVEL_DEBUG  /* 全局DEBUG级别 */
#define LOG_CONFIG_DEBUG_PPP         LOG_LEVEL_DEBUG  /* PPP: DEBUG级别 */
#define LOG_CONFIG_DEBUG_USB         LOG_LEVEL_DEBUG  /* USB: DEBUG级别 */
#define LOG_CONFIG_DEBUG_AT          LOG_LEVEL_DEBUG  /* AT: DEBUG级别 */

/* 应用配置函数 */
static inline void Log_ApplyConfig(void)
{
    /* 应用简洁配置 - 这是默认的，减少输出 */
    Log_SetLevel(LOG_CONFIG_DEFAULT_LEVEL);

    /* 设置各个模块的级别 */
    Log_SetModuleLevel(LOG_MODULE_PPP, LOG_CONFIG_PPP_LEVEL);
    Log_SetModuleLevel(LOG_MODULE_USB, LOG_CONFIG_USB_LEVEL);
    Log_SetModuleLevel(LOG_MODULE_AT, LOG_CONFIG_AT_LEVEL);
    Log_SetModuleLevel(LOG_MODULE_MAIN, LOG_CONFIG_MAIN_LEVEL);

    /* 如果需要更简洁的输出，可以取消下面的注释 */
    /*
    Log_SetLevel(LOG_CONFIG_CLEAN_LEVEL);
    Log_SetModuleLevel(LOG_MODULE_PPP, LOG_CONFIG_CLEAN_PPP);
    Log_SetModuleLevel(LOG_MODULE_USB, LOG_CONFIG_CLEAN_USB);
    Log_SetModuleLevel(LOG_MODULE_AT, LOG_CONFIG_CLEAN_AT);
    */

    /* 如果需要完整的调试输出，可以取消下面的注释 */
    /*
    Log_SetLevel(LOG_CONFIG_DEBUG_LEVEL);
    Log_SetModuleLevel(LOG_MODULE_PPP, LOG_CONFIG_DEBUG_PPP);
    Log_SetModuleLevel(LOG_MODULE_USB, LOG_CONFIG_DEBUG_USB);
    Log_SetModuleLevel(LOG_MODULE_AT, LOG_CONFIG_DEBUG_AT);
    */
}

#endif /* LOG_CONFIG_H */