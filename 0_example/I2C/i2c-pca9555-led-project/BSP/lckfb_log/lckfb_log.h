/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-04-28     LCKFB-YZH    the first version
 */

#ifndef __LCKFB_LOG_H__
#define __LCKFB_LOG_H__

#include "lckfb_log_config.h"
#include <stdarg.h>
#include <stdint.h>

typedef enum
{
    LOG_LVL_DEBUG,
    LOG_LVL_INFO,
    LOG_LVL_WARN,
    LOG_LVL_ERROR,
    LOG_LVL_FATAL
} log_level_t;

typedef void (*send_char_func_t)(char ch);

void log_init(send_char_func_t send_func);
void log_set_filter(log_level_t min_level);
void log_output(log_level_t level, const char *tag, const char *file, int line, const char *fmt, ...);

#if LOG_USE_CUSTOM_TAG
    #ifdef LOG_TAG
        #define LOG_DEBUG(fmt, ...) log_output(LOG_LVL_DEBUG, LOG_TAG, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
        #define LOG_INFO(fmt, ...)  log_output(LOG_LVL_INFO, LOG_TAG, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
        #define LOG_WARN(fmt, ...)  log_output(LOG_LVL_WARN, LOG_TAG, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
        #define LOG_ERROR(fmt, ...) log_output(LOG_LVL_ERROR, LOG_TAG, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
        #define LOG_FATAL(fmt, ...) log_output(LOG_LVL_FATAL, LOG_TAG, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
    #else
        #define LOG_DEBUG(fmt, ...) log_output(LOG_LVL_DEBUG, "NO_TAG", __FILE__, __LINE__, fmt, ##__VA_ARGS__)
        #define LOG_INFO(fmt, ...)  log_output(LOG_LVL_INFO, "NO_TAG", __FILE__, __LINE__, fmt, ##__VA_ARGS__)
        #define LOG_WARN(fmt, ...)  log_output(LOG_LVL_WARN, "NO_TAG", __FILE__, __LINE__, fmt, ##__VA_ARGS__)
        #define LOG_ERROR(fmt, ...) log_output(LOG_LVL_ERROR, "NO_TAG", __FILE__, __LINE__, fmt, ##__VA_ARGS__)
        #define LOG_FATAL(fmt, ...) log_output(LOG_LVL_FATAL, "NO_TAG", __FILE__, __LINE__, fmt, ##__VA_ARGS__)
    #endif
#else
    #define LOG_DEBUG(fmt, ...) log_output(LOG_LVL_DEBUG, NULL, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
    #define LOG_INFO(fmt, ...)  log_output(LOG_LVL_INFO, NULL, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
    #define LOG_WARN(fmt, ...)  log_output(LOG_LVL_WARN, NULL, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
    #define LOG_ERROR(fmt, ...) log_output(LOG_LVL_ERROR, NULL, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
    #define LOG_FATAL(fmt, ...) log_output(LOG_LVL_FATAL, NULL, __FILE__, __LINE__, fmt, ##__VA_ARGS__)
#endif

#endif /* __LCKFB_LOG_H__ */
