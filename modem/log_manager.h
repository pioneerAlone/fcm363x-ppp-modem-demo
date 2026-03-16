/**
 * @file log_manager.h
 * @brief 简单的日志管理系统 - 避免与LwIP PPP宏冲突
 */

#ifndef LOG_MANAGER_H
#define LOG_MANAGER_H

#include <stdint.h>
#include <stdbool.h>

/* 日志级别定义 */
typedef enum {
    LOG_LEVEL_NONE = 0,    /* 关闭所有日志 */
    LOG_LEVEL_ERROR = 1,   /* 仅错误 */
    LOG_LEVEL_WARN = 2,    /* 警告及以上 */
    LOG_LEVEL_INFO = 3,    /* 信息及以上 */
    LOG_LEVEL_DEBUG = 4,   /* 调试及以上 */
    LOG_LEVEL_TRACE = 5    /* 所有日志 */
} log_level_t;

/* 模块ID定义 */
typedef enum {
    LOG_MODULE_PPP = 0,
    LOG_MODULE_USB,
    LOG_MODULE_AT,
    LOG_MODULE_MAIN,
    LOG_MODULE_MAX
} log_module_t;

/* 默认配置 */
#ifndef LOG_MGR_DEFAULT_LEVEL
#define LOG_MGR_DEFAULT_LEVEL LOG_LEVEL_INFO
#endif

#ifndef LOG_MGR_BUFFER_SIZE
#define LOG_MGR_BUFFER_SIZE 512
#endif

/**
 * @brief 初始化日志管理系统
 */
void Log_Init(void);

/**
 * @brief 设置全局日志级别
 * @param level 日志级别
 */
void Log_SetLevel(log_level_t level);

/**
 * @brief 获取当前日志级别
 * @return 当前日志级别
 */
log_level_t Log_GetLevel(void);

/**
 * @brief 设置模块日志级别
 * @param module 模块ID
 * @param level 日志级别
 */
void Log_SetModuleLevel(log_module_t module, log_level_t level);

/**
 * @brief 获取模块日志级别
 * @param module 模块ID
 * @return 模块日志级别
 */
log_level_t Log_GetModuleLevel(log_module_t module);

/**
 * @brief 启用/禁用模块日志
 * @param module 模块ID
 * @param enable true启用，false禁用
 */
void Log_SetModuleEnable(log_module_t module, bool enable);

/**
 * @brief 检查模块是否启用
 * @param module 模块ID
 * @return true启用，false禁用
 */
bool Log_IsModuleEnabled(log_module_t module);

/**
 * @brief 输出日志（内部函数）
 * @param module 模块ID
 * @param level 日志级别
 * @param fmt 格式化字符串
 * @param ... 可变参数
 */
void Log_Output(log_module_t module, log_level_t level, const char *fmt, ...);

/* 日志宏定义 - 使用前缀避免与LwIP冲突 */
#define LOGM_PPP(module, level, ...) \
    do { \
        if (Log_GetLevel() >= (level) && Log_IsModuleEnabled((module))) { \
            Log_Output((module), (level), __VA_ARGS__); \
        } \
    } while(0)

/* PPP模块日志宏 */
#define LOGV_PPP(...) LOGM_PPP(LOG_MODULE_PPP, LOG_LEVEL_TRACE, "[TRACE-PPP] " __VA_ARGS__)
#define LOGD_PPP(...) LOGM_PPP(LOG_MODULE_PPP, LOG_LEVEL_DEBUG, "[DEBUG-PPP] " __VA_ARGS__)
#define LOGI_PPP(...) LOGM_PPP(LOG_MODULE_PPP, LOG_LEVEL_INFO,  "[INFO-PPP] "  __VA_ARGS__)
#define LOGW_PPP(...) LOGM_PPP(LOG_MODULE_PPP, LOG_LEVEL_WARN,  "[WARN-PPP] "  __VA_ARGS__)
#define LOGE_PPP(...) LOGM_PPP(LOG_MODULE_PPP, LOG_LEVEL_ERROR, "[ERROR-PPP] " __VA_ARGS__)

/* USB模块日志宏 */
#define LOGV_USB(...) LOGM_PPP(LOG_MODULE_USB, LOG_LEVEL_TRACE, "[TRACE-USB] " __VA_ARGS__)
#define LOGD_USB(...) LOGM_PPP(LOG_MODULE_USB, LOG_LEVEL_DEBUG, "[DEBUG-USB] " __VA_ARGS__)
#define LOGI_USB(...) LOGM_PPP(LOG_MODULE_USB, LOG_LEVEL_INFO,  "[INFO-USB] "  __VA_ARGS__)
#define LOGW_USB(...) LOGM_PPP(LOG_MODULE_USB, LOG_LEVEL_WARN,  "[WARN-USB] "  __VA_ARGS__)
#define LOGE_USB(...) LOGM_PPP(LOG_MODULE_USB, LOG_LEVEL_ERROR, "[ERROR-USB] " __VA_ARGS__)

/* AT模块日志宏 */
#define LOGV_AT(...) LOGM_PPP(LOG_MODULE_AT, LOG_LEVEL_TRACE, "[TRACE-AT] " __VA_ARGS__)
#define LOGD_AT(...) LOGM_PPP(LOG_MODULE_AT, LOG_LEVEL_DEBUG, "[DEBUG-AT] " __VA_ARGS__)
#define LOGI_AT(...) LOGM_PPP(LOG_MODULE_AT, LOG_LEVEL_INFO,  "[INFO-AT] "  __VA_ARGS__)
#define LOGW_AT(...) LOGM_PPP(LOG_MODULE_AT, LOG_LEVEL_WARN,  "[WARN-AT] "  __VA_ARGS__)
#define LOGE_AT(...) LOGM_PPP(LOG_MODULE_AT, LOG_LEVEL_ERROR, "[ERROR-AT] " __VA_ARGS__)

/* Main模块日志宏 */
#define LOGV_MAIN(...) LOGM_PPP(LOG_MODULE_MAIN, LOG_LEVEL_TRACE, "[TRACE-MAIN] " __VA_ARGS__)
#define LOGD_MAIN(...) LOGM_PPP(LOG_MODULE_MAIN, LOG_LEVEL_DEBUG, "[DEBUG-MAIN] " __VA_ARGS__)
#define LOGI_MAIN(...) LOGM_PPP(LOG_MODULE_MAIN, LOG_LEVEL_INFO,  "[INFO-MAIN] "  __VA_ARGS__)
#define LOGW_MAIN(...) LOGM_PPP(LOG_MODULE_MAIN, LOG_LEVEL_WARN,  "[WARN-MAIN] "  __VA_ARGS__)
#define LOGE_MAIN(...) LOGM_PPP(LOG_MODULE_MAIN, LOG_LEVEL_ERROR, "[ERROR-MAIN] " __VA_ARGS__)

#endif /* LOG_MANAGER_H */
