/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-04-28     LCKFB-YZH    the first version
 */

#if defined(__GNUC__) && !defined(__ARMCC_VERSION)

#include "retarget.h"
#include <_ansi.h>
#include <_syslist.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdint.h>
#include <sys/time.h>
#include <sys/times.h>

#if !defined(OS_USE_SEMIHOSTING)

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

static UART_HandleTypeDef *g_huart;

void retarget_init(UART_HandleTypeDef *huart)
{
    g_huart = huart;

    /* 关闭标准输出缓冲，让 printf 内容立即从串口发出。 */
    setvbuf(stdout, NULL, _IONBF, 0);
}

__attribute__((weak)) int _isatty(int fd)
{
    if ((fd >= STDIN_FILENO) && (fd <= STDERR_FILENO))
    {
        return 1;
    }

    errno = EBADF;
    return 0;
}

int _write(int fd, char *ptr, int len)
{
    HAL_StatusTypeDef hstatus;

    if ((fd == STDOUT_FILENO) || (fd == STDERR_FILENO))
    {
        hstatus = HAL_UART_Transmit(g_huart, (uint8_t *)ptr, (uint16_t)len, HAL_MAX_DELAY);
        if (hstatus == HAL_OK)
        {
            return len;
        }

        errno = EIO;
        return -1;
    }

    errno = EBADF;
    return -1;
}

__attribute__((weak)) int _close(int fd)
{
    if ((fd >= STDIN_FILENO) && (fd <= STDERR_FILENO))
    {
        return 0;
    }

    errno = EBADF;
    return -1;
}

__attribute__((weak)) int _lseek(int fd, int ptr, int dir)
{
    (void)fd;
    (void)ptr;
    (void)dir;

    errno = EBADF;
    return -1;
}

int _read(int fd, char *ptr, int len)
{
    HAL_StatusTypeDef hstatus;

    (void)len;

    if (fd == STDIN_FILENO)
    {
        hstatus = HAL_UART_Receive(g_huart, (uint8_t *)ptr, 1U, HAL_MAX_DELAY);
        if (hstatus == HAL_OK)
        {
            return 1;
        }

        errno = EIO;
        return -1;
    }

    errno = EBADF;
    return -1;
}

__attribute__((weak)) int _fstat(int fd, struct stat *st)
{
    if ((fd >= STDIN_FILENO) && (fd <= STDERR_FILENO))
    {
        st->st_mode = S_IFCHR;
        return 0;
    }

    errno = EBADF;
    return -1;
}

#endif /* !defined(OS_USE_SEMIHOSTING) */

#endif /* defined(__GNUC__) && !defined(__ARMCC_VERSION) */
