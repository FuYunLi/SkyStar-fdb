/*
 * Copyright (c) 2006-2026, LCKFB Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2026-04-28     LCKFB-YZH    the first version
 */

#include "lckfb_log_port.h"
#include "main.h"

extern UART_HandleTypeDef huart1;

static void send_char_to_uart(char ch)
{
    HAL_UART_Transmit(&huart1, (uint8_t *)&ch, 1U, HAL_MAX_DELAY);
}

uint32_t get_timestamp_ms(void)
{
    return HAL_GetTick();
}

void log_port_init(void)
{
    log_init(send_char_to_uart);
    log_set_filter(LOG_LVL_DEBUG);
    LOG_INFO("Log system initialized");
}
