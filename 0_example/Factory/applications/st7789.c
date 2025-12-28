/*
 * Copyright (c) 2025, LCKFB-YZH
 * ST7789 Core Logic & Advanced Graphics
 */

#include "st7789.h"
#include "st7789_port.h"
#include "st7789_font.h"
#include <stdio.h>
#include <string.h>
#include <math.h> // 需要链接数学库 -lm

/*=================== 内部命令定义 ===================*/
#define ST7789_CMD_COL_ADDR_SET            0x2A
#define ST7789_CMD_ROW_ADDR_SET            0x2B
#define ST7789_CMD_MEMORY_WRITE            0x2C
#define ST7789_CMD_MEMORY_DATA_ACCESS_CTRL 0x36
#define ST7789_CMD_INTERFACE_PIXEL_FORMAT  0x3A
#define ST7789_CMD_SLEEP_OUT               0x11
#define ST7789_CMD_DISPLAY_ON              0x29

typedef struct
{
    uint16_t width;
    uint16_t height;
    st7789_dir_t dir;
} st7789_dev_t;

static st7789_dev_t s_lcd =
{
    .width  = ST7789_CFG_DEFAULT_WIDTH,
    .height = ST7789_CFG_DEFAULT_HEIGHT,
    .dir    = ST7789_DIR_PORTRAIT_0
};

/*=================== 辅助宏：颜色字节交换 ===================*/
/*
 * 核心修复点：统一颜色字节序处理
 * 如果 MCU 是小端模式，直接发送 uint16_t 会导致先发低字节后发高字节。
 * 而 ST7789 此时需要先收高字节。
 * 该宏将 0xRRGGBB (RGB565) 的高低字节翻转
 */
#define SWAP_BYTES(color) ((uint16_t)(((color) >> 8) | ((color) << 8)))

/*=================== 底层写命令/数据 ===================*/
static void st7789_write_cmd(uint8_t cmd)
{
    st7789_port_dc_clr(); // Command
    st7789_port_spi_tx(&cmd, 1);
}

static void st7789_write_data8(uint8_t data)
{
    st7789_port_dc_set(); // Data
    st7789_port_spi_tx(&data, 1);
}

static void st7789_write_data16(uint16_t data)
{
    // 这里也要注意，如果 draw_pixel 调用此函数，必须发送交换后的数据
    // 或者在这里统一处理。根据你的 fill_rect 逻辑，我们在上层处理交换更灵活。
    // 但为了 draw_pixel 正确，这里我们按字节发送：先高后低
    uint8_t buf[2] = { (uint8_t)(data >> 8), (uint8_t)(data & 0xFF) };
    st7789_port_dc_set();
    st7789_port_spi_tx(buf, 2);
}

static void st7789_write_datas(const uint8_t *data, size_t len)
{
    if (len == 0U) return;
    st7789_port_dc_set();
    st7789_port_spi_tx(data, len);
}

/*=================== 复位与初始化序列 ===================*/
static void st7789_reset(void)
{
    st7789_port_reset_clr();
    st7789_port_delay_ms(50);
    st7789_port_reset_set();
    st7789_port_delay_ms(120);
}

static void st7789_reg_init(void)
{
    st7789_write_cmd(ST7789_CMD_INTERFACE_PIXEL_FORMAT);
    st7789_write_data8(0x05); /* 16bit */

    st7789_write_cmd(0xB2);
    {
        uint8_t seq[] = {0x0C,0x0C,0x00,0x33,0x33};
        st7789_write_datas(seq, sizeof(seq));
    }

    st7789_write_cmd(0xB7); st7789_write_data8(0x35);
    st7789_write_cmd(0xBB); st7789_write_data8(0x32);
    st7789_write_cmd(0xC2); st7789_write_data8(0x01);
    st7789_write_cmd(0xC3); st7789_write_data8(0x15);
    st7789_write_cmd(0xC4); st7789_write_data8(0x20);
    st7789_write_cmd(0xC6); st7789_write_data8(0x0F);

    st7789_write_cmd(0xD0);
    {
        uint8_t seq[] = {0xA4,0xA1};
        st7789_write_datas(seq, sizeof(seq));
    }

    st7789_write_cmd(0xE0);
    {
        uint8_t seq[] = {0xD0,0x08,0x0E,0x09,0x09,0x05,0x31,0x33,0x48,0x17,0x14,0x15,0x31,0x34};
        st7789_write_datas(seq, sizeof(seq));
    }
    st7789_write_cmd(0xE1);
    {
        uint8_t seq[] = {0xD0,0x08,0x0E,0x09,0x09,0x15,0x31,0x33,0x48,0x17,0x14,0x15,0x31,0x34};
        st7789_write_datas(seq, sizeof(seq));
    }

    st7789_write_cmd(0x21); /* inversion */
    st7789_write_cmd(ST7789_CMD_DISPLAY_ON);
    st7789_write_cmd(ST7789_CMD_MEMORY_WRITE);
}


#define ST7789_BGR_BIT  0x00
/*=================== 核心功能函数 ===================*/
void st7789_set_direction(st7789_dir_t dir)
{
    s_lcd.dir = dir;
    st7789_write_cmd(ST7789_CMD_MEMORY_DATA_ACCESS_CTRL);

    switch(dir)
    {
    case ST7789_DIR_PORTRAIT_0:
        s_lcd.width  = ST7789_CFG_DEFAULT_WIDTH;
        s_lcd.height = ST7789_CFG_DEFAULT_HEIGHT;
        st7789_write_data8(0x00 | ST7789_BGR_BIT);
        break;
    case ST7789_DIR_LANDSCAPE_90:
        s_lcd.width  = ST7789_CFG_DEFAULT_HEIGHT;
        s_lcd.height = ST7789_CFG_DEFAULT_WIDTH;
        st7789_write_data8(0xC0 | ST7789_BGR_BIT);
        break;
    case ST7789_DIR_PORTRAIT_180:
        s_lcd.width  = ST7789_CFG_DEFAULT_WIDTH;
        s_lcd.height = ST7789_CFG_DEFAULT_HEIGHT;
        st7789_write_data8(0x70 | ST7789_BGR_BIT);
        break;
    case ST7789_DIR_LANDSCAPE_270:
        s_lcd.width  = ST7789_CFG_DEFAULT_HEIGHT;
        s_lcd.height = ST7789_CFG_DEFAULT_WIDTH;
        st7789_write_data8(0xA0 | ST7789_BGR_BIT);
        break;
    default:
        break;
    }
}

static void st7789_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    uint16_t xs = x0 + ST7789_CFG_X_OFFSET;
    uint16_t xe = x1 + ST7789_CFG_X_OFFSET;
    uint16_t ys = y0 + ST7789_CFG_Y_OFFSET;
    uint16_t ye = y1 + ST7789_CFG_Y_OFFSET;

    st7789_write_cmd(ST7789_CMD_COL_ADDR_SET);
    st7789_write_data8(xs >> 8); st7789_write_data8(xs & 0xFF);
    st7789_write_data8(xe >> 8); st7789_write_data8(xe & 0xFF);

    st7789_write_cmd(ST7789_CMD_ROW_ADDR_SET);
    st7789_write_data8(ys >> 8); st7789_write_data8(ys & 0xFF);
    st7789_write_data8(ye >> 8); st7789_write_data8(ye & 0xFF);

    st7789_write_cmd(ST7789_CMD_MEMORY_WRITE);
}

void st7789_fill_rect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    if (x0 > x1 || y0 > y1) return;
    if (x1 >= s_lcd.width)  x1 = s_lcd.width -1;
    if (y1 >= s_lcd.height) y1 = s_lcd.height-1;

    st7789_set_window(x0, y0, x1, y1);

    uint32_t pixels = (uint32_t)(x1 - x0 + 1) * (uint32_t)(y1 - y0 + 1);
    uint16_t buffer[512]; // 1KB 缓冲区
    uint32_t block_size = 512;

    // 之前这里是正确的：手动交换了字节序
    uint16_t color_swapped = SWAP_BYTES(color);

    for (int i = 0; i < block_size; i++)
    {
        buffer[i] = color_swapped;
    }

    st7789_port_dc_set();
    while (pixels > 0)
    {
        uint32_t current_chunk = (pixels > block_size) ? block_size : pixels;
        // 注意：SPI以字节流发送，buffer内容如果是交换过的(0x00F8)，小端MCU内存里是 F8 00
        // 发送顺序: F8, 00。 ST7789收到高字节F8，低字节00 -> 0xF800 (红色)。
        st7789_port_spi_tx((const uint8_t *)buffer, current_chunk * 2);
        pixels -= current_chunk;
    }
}

void st7789_clear(uint16_t color)
{
    st7789_fill_rect(0, 0, s_lcd.width-1, s_lcd.height-1, color);
}

void st7789_draw_pixel(uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= s_lcd.width || y >= s_lcd.height) return;
    st7789_set_window(x, y, x, y);
    // st7789_write_data16 内部是拆分字节发送的，所以直接传原始 color 即可
    // 因为 st7789_write_data16 实现是： buf[0] = data>>8 (高字节), buf[1] = data&0xFF (低字节)
    st7789_write_data16(color);
}

/**
 * @brief Bresenham 直线算法
 * 嵌入式绘图的基石。所有 3D 线框、多边形都依赖它。
 */
void st7789_draw_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    int16_t dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int16_t dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int16_t err = dx + dy, e2;

    for (;;) {
        st7789_draw_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void st7789_draw_bitmap565(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint8_t *data)
{
    if (x + w > s_lcd.width || y + h > s_lcd.height) return;
    st7789_set_window(x, y, x + w - 1, y + h - 1);
    // 假设外部传入的 bitmap 数据本身已经是 Big-Endian 格式的字节流
    st7789_write_datas(data, (size_t)w * h * 2);
}

rt_err_t st7789_init(const char *spi_bus_name)
{
    if (st7789_port_init(spi_bus_name, ST7789_SPI_DEV_NAME) != RT_EOK)
    {
        return RT_ERROR;
    }

    st7789_port_backlight_off();
    st7789_reset();
    st7789_write_cmd(ST7789_CMD_SLEEP_OUT);
    st7789_port_delay_ms(200);

    st7789_set_direction(ST7789_DIR_PORTRAIT_0);
    st7789_reg_init();
    st7789_clear(ST7789_COLOR_BLACK);
    st7789_port_backlight_on();

    return RT_EOK;
}

uint16_t st7789_width(void) { return s_lcd.width; }
uint16_t st7789_height(void) { return s_lcd.height; }

/*=================== 字符/图形逻辑 ===================*/

void st7789_draw_char(uint16_t x, uint16_t y, char c, uint16_t color, uint16_t bg, uint8_t scale)
{
    if (x >= s_lcd.width || y >= s_lcd.height) return;
    if (c < 0x20 || c > 0x7E) c = '?';

    uint8_t font_w = 5;
    uint8_t font_h = 7;
    uint16_t real_w = font_w * scale;
    uint16_t real_h = font_h * scale;

    /* 注意：大字号时 Buffer 可能会炸栈，请根据实际 MCU RAM 调整或改为静态/动态内存 */
    uint16_t buffer[20 * 28]; // max scale=4
    if (scale > 4) return; // 简单保护

    const uint8_t *glyph = st7789_font5x7[c - 0x20];
    uint32_t index = 0;

    // === 修复开始：预先计算交换后的颜色值 ===
    // 这样在循环填充 buffer 时，直接填入正确字节序的数据
    uint16_t color_swapped = SWAP_BYTES(color);
    uint16_t bg_swapped    = SWAP_BYTES(bg);
    // === 修复结束 ===

    for (uint16_t r = 0; r < font_h; r++)
    {
        for (uint8_t sy = 0; sy < scale; sy++)
        {
            for (uint16_t col = 0; col < font_w; col++)
            {
                uint8_t pixel_on = (glyph[col] >> r) & 0x01;
                // 使用交换后的颜色值
                uint16_t draw_color = pixel_on ? color_swapped : bg_swapped;
                for (uint8_t sx = 0; sx < scale; sx++)
                {
                    buffer[index++] = draw_color;
                }
            }
        }
    }

    st7789_set_window(x, y, x + real_w - 1, y + real_h - 1);
    st7789_port_dc_set();
    st7789_port_spi_tx((uint8_t *)buffer, index * 2);
}

void st7789_draw_string(uint16_t x, uint16_t y, const char *str, uint16_t color, uint16_t bg, uint8_t scale)
{
    while (*str)
    {
        if (x + 6 * scale >= s_lcd.width) {
            x = 0;
            y += 8 * scale;
            if (y >= s_lcd.height) break;
        }

        st7789_draw_char(x, y, *str++, color, bg, scale);

        // 如果背景色需要填充字符间隔，这里也需要注意。
        // st7789_fill_rect 内部已经做了 Swap，所以这里直接传原始 bg 即可，不需要改动。
        if (bg != color) {
             st7789_fill_rect(x + 5*scale, y, x + 6*scale - 1, y + 7*scale - 1, bg);
        }
        x += 6 * scale;
    }
}

/*=================== 新增：数值显示 ===================*/

/**
 * @brief 显示整数
 * @param len: 显示的最少位数，不足补0。例如 len=3, num=5 -> "005"
 */
void st7789_show_int(uint16_t x, uint16_t y, int32_t num, uint8_t len, uint16_t color, uint16_t bg, uint8_t scale)
{
    char buf[16];
    if (len > 15) len = 15;
    // 构造格式化字符串，例如 "%03d"
    char fmt[8];
    sprintf(fmt, "%%0%dd", len);
    sprintf(buf, fmt, num);
    st7789_draw_string(x, y, buf, color, bg, scale);
}

/**
 * @brief 显示浮点数
 * @param len: 整数部分最少位数 (不包含小数点和小数)
 * @param frac: 小数点后保留位数
 */
void st7789_show_float(uint16_t x, uint16_t y, float num, uint8_t len, uint8_t frac, uint16_t color, uint16_t bg, uint8_t scale)
{
    char buf[20];
    if (len > 10) len = 10;
    if (frac > 6) frac = 6;

    // 构造格式化字符串，例如 "%03.2f"
    char fmt[10];
    sprintf(fmt, "%%0%d.%df", len + frac + 1, frac);

    snprintf(buf, sizeof(buf), fmt, num); // 修正了原来的 snprintf 参数调用，之前可能没用到 fmt

    st7789_draw_string(x, y, buf, color, bg, scale);
}
/**
 * @brief 绘制进度条边框（仅需调用一次）
 */
void st7789_draw_progress_bar_border(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    st7789_draw_line(x, y, x+w, y, color);
    st7789_draw_line(x, y+h, x+w, y+h, color);
    st7789_draw_line(x, y, x, y+h, color);
    st7789_draw_line(x+w, y, x+w, y+h, color);
}

/**
 * @brief 增量更新进度条
 */
void st7789_update_progress_bar(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                                uint8_t last_percent, uint8_t now_percent,
                                uint16_t f_color, uint16_t b_color)
{
    if (now_percent > 100) now_percent = 100;
    if (last_percent > 100) last_percent = 100;
    if (now_percent == last_percent) return; // 没有变化直接退出

    // 内部绘图区域计算（缩进2像素）
    uint16_t inner_x = x + 2;
    uint16_t inner_y = y + 2;
    uint16_t inner_w = w - 4;
    uint16_t inner_h = h - 4;

    // 计算宽度像素
    uint16_t last_bar_w = (uint32_t)inner_w * last_percent / 100;
    uint16_t now_bar_w  = (uint32_t)inner_w * now_percent / 100;

    // 情况A：进度增加 (绘制新增的前景颜色)
    if (now_percent > last_percent)
    {
        // 只填充从 last_bar_w 到 now_bar_w 的这一段
        // 起始X坐标 = inner_x + 旧宽度
        // 结束X坐标 = inner_x + 新宽度 - 1
        if (now_bar_w > last_bar_w)
        {
            st7789_fill_rect(inner_x + last_bar_w, inner_y,
                             inner_x + now_bar_w - 1, inner_y + inner_h - 1,
                             f_color);
        }
    }
    // 情况B：进度减少 (清除多余部分，填充背景色)
    else
    {
        // 清除从 now_bar_w 到 last_bar_w 的这一段
        if (last_bar_w > now_bar_w)
        {
            st7789_fill_rect(inner_x + now_bar_w, inner_y,
                             inner_x + last_bar_w - 1, inner_y + inner_h - 1,
                             b_color);
        }
    }
}

void st7789_demo(void)
{
    st7789_clear(ST7789_COLOR_BLACK);

    /* 1. 文本与数值显示测试 */
    st7789_draw_string(10, 10, "LCKFB 2.0 in screen", ST7789_COLOR_YELLOW, ST7789_COLOR_BLACK, 2);

    st7789_draw_string(10, 50, "Int:", ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
    st7789_show_int(70, 50, 1024, 4, ST7789_COLOR_GREEN, ST7789_COLOR_BLACK, 2);

    st7789_draw_string(10, 80, "Flt:", ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
    st7789_show_float(70, 80, 3.14159, 1, 4, ST7789_COLOR_RED, ST7789_COLOR_BLACK, 2);

    // 步骤1: 预先绘制空边框 (只画一次！)
    st7789_draw_progress_bar_border(10, 140, 220, 20, ST7789_COLOR_BLUE);

    uint8_t current_p = 0;

    for(int i = 0; i <= 100; i++)
    {
        // 步骤2: 增量更新
        st7789_update_progress_bar(10, 140, 220, 20, current_p, i, ST7789_COLOR_BLUE, ST7789_COLOR_BLACK);

        st7789_show_int(180, 120, i, 3, ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);
        st7789_draw_char(220, 120, '%', ST7789_COLOR_WHITE, ST7789_COLOR_BLACK, 2);

        current_p = i; // 更新状态
        rt_thread_mdelay(20); // 延时缩短，利用刷新率
    }

    rt_thread_mdelay(1000);

    /* 测试刷屏性能 */
    st7789_fill_rect(20, 180, 220, 300, ST7789_COLOR_WHITE);
    rt_thread_mdelay(100);
    st7789_fill_rect(20, 180, 220, 300, ST7789_COLOR_BLACK);
    rt_thread_mdelay(100);
    st7789_fill_rect(20, 180, 220, 300, ST7789_COLOR_BLUE);
    rt_thread_mdelay(100);
    st7789_fill_rect(20, 180, 220, 300, ST7789_COLOR_RED);
    rt_thread_mdelay(100);
    st7789_fill_rect(20, 180, 220, 300, ST7789_COLOR_GREEN);
    rt_thread_mdelay(100);
    st7789_fill_rect(20, 180, 220, 300, ST7789_COLOR_BLACK);
    rt_thread_mdelay(100);
    st7789_fill_rect(20, 180, 220, 300, ST7789_COLOR_CYAN);
    rt_thread_mdelay(100);
    st7789_fill_rect(20, 180, 220, 300, ST7789_COLOR_MAGENTA);
    rt_thread_mdelay(100);
    st7789_fill_rect(20, 180, 220, 300, ST7789_COLOR_GREEN);
    rt_thread_mdelay(100);
    st7789_fill_rect(20, 180, 220, 300, ST7789_COLOR_YELLOW);
    rt_thread_mdelay(100);
    st7789_fill_rect(20, 180, 220, 300, ST7789_COLOR_GRAY);
    rt_thread_mdelay(100);
    st7789_fill_rect(20, 180, 220, 300, ST7789_COLOR_ORANGE);
    rt_thread_mdelay(500);

    // st7789_clear(ST7789_COLOR_WHITE);
}