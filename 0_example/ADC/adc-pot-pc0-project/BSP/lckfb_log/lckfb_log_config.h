/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-04-28     LCKFB-YZH    the first version
 */

#ifndef __LCKFB_LOG_CONFIG_H__
#define __LCKFB_LOG_CONFIG_H__

/* 是否开启终端颜色输出。 */
#define LOG_ENABLE_COLOR        1

/* 是否显示文件名和行号。 */
#define LOG_SHOW_FILENAME_LINE  0

/* 是否使用模块自定义标签。 */
#define LOG_USE_CUSTOM_TAG      1

/* 是否显示系统时间戳。 */
#define LOG_SHOW_TIMESTAMP      1

/* 是否显示日志等级文本。 */
#define LOG_USE_LOG_LEVEL       0

#if LOG_ENABLE_COLOR
    #define LOG_COLOR_DEBUG     "\033[0m"
    #define LOG_COLOR_INFO      "\033[0;32m"
    #define LOG_COLOR_WARN      "\033[0;33m"
    #define LOG_COLOR_ERROR     "\033[0;31m"
    #define LOG_COLOR_FATAL     "\033[1;31m"
    #define LOG_COLOR_RESET     "\033[0m"
#else
    #define LOG_COLOR_DEBUG     ""
    #define LOG_COLOR_INFO      ""
    #define LOG_COLOR_WARN      ""
    #define LOG_COLOR_ERROR     ""
    #define LOG_COLOR_FATAL     ""
    #define LOG_COLOR_RESET     ""
#endif

#endif /* __LCKFB_LOG_CONFIG_H__ */
