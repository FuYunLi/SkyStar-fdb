/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-04-28     LCKFB-YZH    the first version
 */

#include "lckfb_log.h"
#include "lckfb_log_port.h"
#include <stdio.h>
#include <string.h>

static send_char_func_t g_send_char = NULL;
static log_level_t g_min_level = LOG_LVL_DEBUG;
static uint8_t g_use_timestamp = LOG_SHOW_TIMESTAMP;

void log_init(send_char_func_t send_func)
{
    g_send_char = send_func;
}

void log_set_filter(log_level_t min_level)
{
    g_min_level = min_level;
}

static void send_string(const char *str)
{
    if ((g_send_char == NULL) || (str == NULL))
    {
        return;
    }

    while (*str != '\0')
    {
        g_send_char(*str);
        str++;
    }
}

static void get_level_info(log_level_t level, const char **str, const char **color)
{
    static const char *strings[] =
    {
        "DEBUG", "INFO", "WARN", "ERROR", "FATAL"
    };
    static const char *colors[] =
    {
        LOG_COLOR_DEBUG,
        LOG_COLOR_INFO,
        LOG_COLOR_WARN,
        LOG_COLOR_ERROR,
        LOG_COLOR_FATAL
    };

    *str = strings[level];
    *color = colors[level];
}

#if LOG_SHOW_FILENAME_LINE
static const char *get_basename(const char *path)
{
    const char *name = strrchr(path, '/');
    const char *alt_name = strrchr(path, '\\');

    if ((alt_name != NULL) && ((name == NULL) || (alt_name > name)))
    {
        name = alt_name;
    }

    return (name != NULL) ? (name + 1) : path;
}
#endif

void log_output(log_level_t level, const char *tag, const char *file, int line, const char *fmt, ...)
{
    const char *level_str;
    const char *level_color;
    char header[128];
    char msg_buf[256];
    char *p = header;
    int remain = sizeof(header);
    int ret;
    va_list args;

    if ((g_send_char == NULL) || (level < g_min_level))
    {
        return;
    }

    get_level_info(level, &level_str, &level_color);

    ret = snprintf(p, (size_t)remain, "%s", level_color);
    if ((ret > 0) && (ret < remain))
    {
        p += ret;
        remain -= ret;
    }

    if (g_use_timestamp != 0U)
    {
        uint32_t timestamp = get_timestamp_ms();

        ret = snprintf(p,
                       (size_t)remain,
                       "[%lu.%03lu] ",
                       (unsigned long)(timestamp / 1000U),
                       (unsigned long)(timestamp % 1000U));
        if ((ret > 0) && (ret < remain))
        {
            p += ret;
            remain -= ret;
        }
    }

    if (tag != NULL)
    {
        ret = snprintf(p, (size_t)remain, "[%s] ", tag);
        if ((ret > 0) && (ret < remain))
        {
            p += ret;
            remain -= ret;
        }
    }

#if LOG_SHOW_FILENAME_LINE
    const char *base_name = get_basename(file);

    ret = snprintf(p, (size_t)remain, "[%s:%d] ", base_name, line);
    if ((ret > 0) && (ret < remain))
    {
        p += ret;
        remain -= ret;
    }
#else
    (void)file;
    (void)line;
#endif

#if LOG_USE_LOG_LEVEL
    ret = snprintf(p, (size_t)remain, "[%s] ", level_str);
    if ((ret > 0) && (ret < remain))
    {
        p += ret;
        remain -= ret;
    }
#else
    (void)level_str;
#endif

    send_string(header);

    va_start(args, fmt);
    vsnprintf(msg_buf, sizeof(msg_buf), fmt, args);
    va_end(args);

    send_string(msg_buf);
    send_string(LOG_COLOR_RESET);
    send_string("\r\n");
}
