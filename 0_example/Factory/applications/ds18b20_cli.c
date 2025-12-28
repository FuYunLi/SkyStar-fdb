/*
 * DS18B20 多设备 1-Wire 驱动 (bit-bang 实现) 适用于 RT-Thread v5.1.0
 * MCU: STM32F407 (默认引脚: PA8)
 *
 * 命令集合（整合为一个主命令 ds18b20）：
 *   - ds18b20 scan            : 枚举所有设备并打印 ROM 码
 *   - ds18b20 all             : 转换并读取所有温度
 *   - ds18b20 read <id|rom>   : 通过索引或 ROM 码读取指定设备
 *   - ds18b20 legacy          : 传统单设备读取方式，只有一个设备的时候可用
 *
 * 注意事项：
 *   - 推荐使用外部供电（非寄生），DQ 需接 4.7k 上拉到 3.3V
 *   - 若时序不稳定，可开启 OW_IRQ_SAFE，在位操作期间关闭中断
 */

#include <rtthread.h>
#include <rtdevice.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include "board.h"
#include <drv_gpio.h>

#ifndef DS18B20_PIN
#define DS18B20_PIN  GET_PIN(A, 8)  // 默认使用 PA8
#endif

#ifndef DS18B20_MAX_DEVICES
#define DS18B20_MAX_DEVICES 16      // 最大支持设备数量
#endif

// 开启可打印调试日志
#define DS18B20_DEBUG 0

// 1-Wire 位操作期间是否关闭中断，防止时序抖动
#ifndef OW_IRQ_SAFE
#define OW_IRQ_SAFE 1
#endif

#if OW_IRQ_SAFE
#define OW_CRITICAL_ENTER() rt_base_t __level = rt_hw_interrupt_disable() // 进入关键区，关中断
#define OW_CRITICAL_EXIT()  rt_hw_interrupt_enable(__level)              // 退出关键区，恢复中断
#else
#define OW_CRITICAL_ENTER()
#define OW_CRITICAL_EXIT()
#endif

// 1-Wire 时序参数（单位：微秒）
#define OW_RESET_LOW_US        540
#define OW_PRESENCE_SAMPLE_US   80
#define OW_SLOT_TOTAL_US        70
#define OW_WRITE1_LOW_US         8
#define OW_WRITE0_LOW_US        65
#define OW_READ_INIT_LOW_US      4
#define OW_READ_SAMPLE_US       12

/* --- 1-Wire 硬件操作相关函数 --- */

// 驱动总线拉低
static void ow_drive_low(void)
{
    rt_pin_mode(DS18B20_PIN, PIN_MODE_OUTPUT_OD);
    rt_pin_write(DS18B20_PIN, PIN_LOW);
}

// 释放总线（输出高-开漏，需外部上拉）
static void ow_release_bus(void)
{
    rt_pin_mode(DS18B20_PIN, PIN_MODE_OUTPUT_OD);
    rt_pin_write(DS18B20_PIN, PIN_HIGH); // 释放，靠外部上拉
}

// 设置为输入（带上拉）
static void ow_line_input(void)
{
    rt_pin_mode(DS18B20_PIN, PIN_MODE_INPUT_PULLUP);
}

// 复位并检测存在脉冲，存在返回0，否则-1
static int ow_reset(void)
{
    int presence = 0;
    ow_release_bus();
    rt_hw_us_delay(5);

    OW_CRITICAL_ENTER();
    ow_drive_low();
    rt_hw_us_delay(OW_RESET_LOW_US);
    ow_release_bus();
    ow_line_input();
    rt_hw_us_delay(OW_PRESENCE_SAMPLE_US);
    presence = (rt_pin_read(DS18B20_PIN) == 0);  // 0为有设备响应
    OW_CRITICAL_EXIT();

    rt_hw_us_delay(OW_RESET_LOW_US); // 等待窗口结束
    ow_release_bus();

#if DS18B20_DEBUG
    rt_kprintf("ow_reset: presence=%d\r\n", presence);
#endif
    return presence ? 0 : -1;
}

// 写入1位数据
static void ow_write_bit(int bit)
{
    ow_drive_low();
    if (bit)
    {
        rt_hw_us_delay(OW_WRITE1_LOW_US);
        ow_release_bus();
        rt_hw_us_delay(OW_SLOT_TOTAL_US - OW_WRITE1_LOW_US);
    }
    else
    {
        rt_hw_us_delay(OW_WRITE0_LOW_US);
        ow_release_bus();
        rt_hw_us_delay(OW_SLOT_TOTAL_US - OW_WRITE0_LOW_US);
    }
}

// 读取1位数据
static int ow_read_bit(void)
{
    int bit;
    OW_CRITICAL_ENTER();
    ow_drive_low();
    rt_hw_us_delay(OW_READ_INIT_LOW_US);
    ow_release_bus();
    ow_line_input();
    rt_hw_us_delay(OW_READ_SAMPLE_US);
    bit = rt_pin_read(DS18B20_PIN); // 读取数据位
    OW_CRITICAL_EXIT();

    rt_hw_us_delay(OW_SLOT_TOTAL_US - OW_READ_INIT_LOW_US - OW_READ_SAMPLE_US); // 补齐时序
    ow_release_bus();
    return bit;
}

// 写入1字节数据
// 优化后的写字节函数（一次关中断）
static void ow_write_byte(uint8_t byte)
{
    OW_CRITICAL_ENTER();
    for (int i = 0; i < 8; i++)
    {
        ow_drive_low();
        if (byte & 0x01)
        {
            rt_hw_us_delay(OW_WRITE1_LOW_US);
            ow_release_bus();
            rt_hw_us_delay(OW_SLOT_TOTAL_US - OW_WRITE1_LOW_US);
        }
        else
        {
            rt_hw_us_delay(OW_WRITE0_LOW_US);
            ow_release_bus();
            rt_hw_us_delay(OW_SLOT_TOTAL_US - OW_WRITE0_LOW_US);
        }
        byte >>= 1;
    }
    OW_CRITICAL_EXIT();
}

// 读取1字节数据
static uint8_t ow_read_byte(void)
{
    uint8_t v = 0;
    for (int i = 0; i < 8; i++)
    {
        int b = ow_read_bit();
        v |= (b ? 1 : 0) << i;
    }
    return v;
}

/* Dallas/Maxim CRC8 校验（于校验 ROM/Scratchpad） */
static uint8_t ow_crc8(const uint8_t *data, int len)
{
    uint8_t crc = 0;
    for (int i = 0; i < len; i++)
    {
        uint8_t in = data[i];
        for (int b = 0; b < 8; b++)
        {
            uint8_t mix = (crc ^ in) & 0x01;
            crc >>= 1;
            if (mix) crc ^= 0x8C;
            in >>= 1;
        }
    }
    return crc;
}

// ROM 码转字符串
static void rom_to_string(const uint8_t rom[8], char *out, int outlen)
{
    rt_snprintf(out, outlen,
                "%02X-%02X%02X%02X%02X%02X%02X-%02X",
                rom[0], rom[1], rom[2], rom[3], rom[4], rom[5], rom[6], rom[7]);
}

// 字符串转 ROM 码（支持带-、:、空格分隔）
static int parse_rom_string(const char *s, uint8_t rom[8])
{
    uint8_t bytes[8] = {0};
    int hexn = 0;
    int len = (int)rt_strlen(s);
    for (int i = 0; i < len; i++)
    {
        char c = s[i];
        if (c == '-' || c == ':' || c == ' ') continue;
        if (!isxdigit((unsigned char)c)) return -1;
        if (hexn >= 16) return -1;

        int val = 0;
        if (c >= '0' && c <= '9') val = c - '0';
        else if (c >= 'a' && c <= 'f') val = c - 'a' + 10;
        else val = c - 'A' + 10;

        if ((hexn & 1) == 0) bytes[hexn >> 1] = (uint8_t)(val << 4);
        else bytes[hexn >> 1] |= (uint8_t)val;
        hexn++;
    }
    if (hexn != 16) return -1;
    memcpy(rom, bytes, 8);
    return 0;
}

/* 跳过ROM，启动所有设备转换，等待完成或超时 */
static int ds18b20_convert_all(int timeout_ms)
{
    if (ow_reset() != 0) return -1;
    ow_write_byte(0xCC); // 跳过 ROM
    ow_write_byte(0x44); // 启动温度转换

    // 轮询：总线为高说明转换完成
    while (timeout_ms-- > 0)
    {
        if (ow_read_bit()) return 0;
        rt_thread_mdelay(1);
    }
    return -2; // 超时
}

/* 读取指定 ROM 设备的温度（单位：摄氏度），成功返回0 */
static int ds18b20_read_by_rom(const uint8_t rom[8], float *out_c)
{
    if (!out_c) return -5;
    if (ow_reset() != 0) return -1;

    ow_write_byte(0x55); // 匹配 ROM
    for (int i = 0; i < 8; i++) ow_write_byte(rom[i]);
    ow_write_byte(0xBE); // 读 Scratchpad

    uint8_t sp[9];
    for (int i = 0; i < 9; i++) sp[i] = ow_read_byte();
    if (ow_crc8(sp, 8) != sp[8]) return -3; // CRC 校验

    int16_t raw = (int16_t)((sp[1] << 8) | sp[0]);
    // 根据配置字节做分辨率掩码
    uint8_t cfg = sp[4];
    uint8_t res = (cfg >> 5) & 0x03; // 0:9b,1:10b,2:11b,3:12b
    switch (res)
    {
    case 0: raw &= ~0x0007; break;
    case 1: raw &= ~0x0003; break;
    case 2: raw &= ~0x0001; break;
    default: break;
    }

    *out_c = (float)raw / 16.0f;
    return 0;
}

// 快速路径：若仅1个设备，直接用 READ_ROM 读取
static int onewire_read_rom_if_single(uint8_t rom[8])
{
    if (ow_reset() != 0) return 0;
    ow_write_byte(0x33); // READ ROM

    for (int i = 0; i < 8; i++) rom[i] = ow_read_byte();
    if (ow_crc8(rom, 7) == rom[7]) return 1;
    return 0; // CRC 错误，可能有多个设备
}

/* 1-Wire ROM 搜索（Maxim AN187），返回发现的设备数 */
static int onewire_search_all(uint8_t roms[][8], int max_devices)
{
    int count = 0;
    // 快速路径：仅1个设备时更简单
    uint8_t single[8];
    int n_single = onewire_read_rom_if_single(single);
    if (n_single == 1)
    {
        memcpy(roms[0], single, 8);
        return 1;
    }

    // 标准搜索
    uint8_t rom[8] = {0};
    int last_discrepancy = 0;
    int last_device_flag = 0;

    while (!last_device_flag && count < max_devices)
    {
        int id_bit_number = 1, last_zero = 0, rom_byte_number = 0;
        uint8_t rom_byte_mask = 1;

        if (ow_reset() != 0) break;
        ow_write_byte(0xF0); // SEARCH ROM

        // 构造一个 64 位 ROM
        while (rom_byte_number < 8)
        {
            int id_bit = ow_read_bit();
            int cmp_id_bit = ow_read_bit();

            if (id_bit == 1 && cmp_id_bit == 1) return count; // 没有设备参与

            int search_direction;
            if (id_bit != cmp_id_bit)
            {
                search_direction = id_bit;
            }
            else
            {
                if (id_bit_number < last_discrepancy)
                    search_direction = ((rom[rom_byte_number] & rom_byte_mask) != 0);
                else
                    search_direction = (id_bit_number == last_discrepancy);

                if (search_direction == 0)
                    last_zero = id_bit_number;
            }

            if (search_direction)
                rom[rom_byte_number] |= rom_byte_mask;
            else
                rom[rom_byte_number] &= (uint8_t)~rom_byte_mask;

            ow_write_bit(search_direction);

            id_bit_number++;
            rom_byte_mask <<= 1;
            if (rom_byte_mask == 0)
            {
                rom_byte_number++;
                rom_byte_mask = 1;
            }
        }

        last_discrepancy = last_zero;
        if (last_discrepancy == 0) last_device_flag = 1;

        // CRC 校验
        if (ow_crc8(rom, 7) == rom[7])
        {
            memcpy(roms[count], rom, 8);
            count++;
        }
#ifdef DS18B20_DEBUG
        else
        {
            char s[32];
            rom_to_string(rom, s, sizeof(s));
            rt_kprintf("Search: CRC fail for %s\r\n", s);
        }
#endif
    }

    return count;
}

/* ========== 主命令行接口：ds18b20 ========== */
/*
 * 用法:
 *   ds18b20 scan            : 搜索并列出所有 DS18B20 设备
 *   ds18b20 all             : 转换并读取所有设备温度
 *   ds18b20 read <id|rom>   : 按索引或 ROM 读取某一设备温度
 *   ds18b20 legacy          : 单设备原始读取方式
 */
static int ds18b20(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("用法:\r\n");
        rt_kprintf("  ds18b20 scan\r\n");
        rt_kprintf("  ds18b20 all\r\n");
        rt_kprintf("  ds18b20 read <index|ROM>\r\n");
        rt_kprintf("  ds18b20 legacy\r\n");
        return -1;
    }

    // 释放总线，避免残留电平影响
    ow_release_bus();

    if (rt_strcmp(argv[1], "scan") == 0)
    {
        // 扫描所有设备并打印 ROM
        uint8_t roms[DS18B20_MAX_DEVICES][8];
        int n = onewire_search_all(roms, DS18B20_MAX_DEVICES);

        if (n <= 0)
        {
            rt_kprintf("未找到 DS18B20 设备 (PA8 上无响应)\r\n");
            return -1;
        }

        rt_kprintf("发现 %d 个设备:\r\n", n);
        for (int i = 0; i < n; i++)
        {
            char s[32];
            rom_to_string(roms[i], s, sizeof(s));
            rt_kprintf("  [%d] ROM=%s", i, s);
            if (roms[i][0] != 0x28)
                rt_kprintf(" (family=0x%02X?)", roms[i][0]);
            rt_kprintf("\r\n");
        }
        return 0;
    }
    else if (rt_strcmp(argv[1], "all") == 0)
    {
        // 转换并读取所有设备温度
        uint8_t roms[DS18B20_MAX_DEVICES][8];
        int n = onewire_search_all(roms, DS18B20_MAX_DEVICES);
        if (n <= 0)
        {
            rt_kprintf("未发现 DS18B20 (PA8)\r\n");
            return -1;
        }

        int rc = ds18b20_convert_all(850); // 12位分辨率最大 750ms，适当冗余
        if (rc != 0)
        {
            rt_kprintf("转换超时或总线错误 (%d)\r\n", rc);
        }

        for (int i = 0; i < n; i++)
        {
            float t = 0.0f;
            char s[32];
            rom_to_string(roms[i], s, sizeof(s));
            int r = ds18b20_read_by_rom(roms[i], &t);
            if (r == 0)
                rt_kprintf("[%d] %s : %.4f C\r\n", i, s, t);
            else
                rt_kprintf("[%d] %s : 读取失败 %d\r\n", i, s, r);
        }
        return 0;
    }
    else if (rt_strcmp(argv[1], "read") == 0)
    {
        // 读取指定设备温度
        if (argc != 3)
        {
            rt_kprintf("用法:\r\n");
            rt_kprintf("  ds18b20 read <index>\r\n");
            rt_kprintf("  ds18b20 read <ROM-hex> (如 28FF4C60164203F2 或 28-FF4C60164203-F2)\r\n");
            return -1;
        }

        uint8_t roms[DS18B20_MAX_DEVICES][8];
        int n = onewire_search_all(roms, DS18B20_MAX_DEVICES);
        if (n <= 0)
        {
            rt_kprintf("未发现设备\r\n");
            return -1;
        }

        float t = 0.0f;
        int r = -1;

        // 判断参数为数字索引还是 ROM 字符串
        int is_num = 1;
        for (const char *p = argv[2]; *p; ++p)
        {
            if (!isdigit((unsigned char)*p)) { is_num = 0; break; }
        }

        if (is_num)
        {
            int idx = atoi(argv[2]);
            if (idx < 0 || idx >= n)
            {
                rt_kprintf("索引超出范围 [0..%d]\r\n", n-1);
                return -1;
            }
            ds18b20_convert_all(850); // 即使超时也尝试读取
            r = ds18b20_read_by_rom(roms[idx], &t);

            char s[32]; rom_to_string(roms[idx], s, sizeof(s));
            if (r == 0)
                rt_kprintf("[%d] %s : %.4f C\r\n", idx, s, t);
            else
                rt_kprintf("[%d] %s : 读取失败 %d\r\n", idx, s, r);

            return r;
        }
        else
        {
            uint8_t rom[8];
            if (parse_rom_string(argv[2], rom) != 0)
            {
                rt_kprintf("ROM 字符串无效。示例: 28FF4C60164203F2\r\n");
                return -1;
            }
            if (rom[0] != 0x28)
            {
                rt_kprintf("警告: family code 0x%02X (期望 0x28)\r\n", rom[0]);
            }
            if (ow_crc8(rom, 7) != rom[7])
            {
                rt_kprintf("警告: ROM CRC 不匹配（输入错误？）\r\n");
            }

            ds18b20_convert_all(850); // 即使超时也尝试读取
            r = ds18b20_read_by_rom(rom, &t);

            char s[32]; rom_to_string(rom, s, sizeof(s));
            if (r == 0)
                rt_kprintf("%s : %.4f C\r\n", s, t);
            else
                rt_kprintf("%s : 读取失败 %d\r\n", s, r);

            return r;
        }
    }
    else if (rt_strcmp(argv[1], "legacy") == 0)
    {
        // 单设备兼容命令（老版本接口）
        if (ow_reset() != 0)
        {
            rt_kprintf("DS18B20 错误: PA8 无响应/未检测到设备\r\n");
            return -1;
        }

        ow_write_byte(0xCC); // Skip ROM
        ow_write_byte(0x44); // Convert T

        int timeout_ms = 1000;
        while (timeout_ms-- > 0)
        {
            if (ow_read_bit()) break;
            rt_thread_mdelay(1);
        }
        if (timeout_ms <= 0)
        {
            rt_kprintf("DS18B20 错误: 转换超时\r\n");
            return -2;
        }

        if (ow_reset() != 0)
        {
            rt_kprintf("DS18B20 错误: 总线丢失\r\n");
            return -1;
        }
        ow_write_byte(0xCC);
        ow_write_byte(0xBE);
        uint8_t temp_l = ow_read_byte();
        uint8_t temp_h = ow_read_byte();
        int16_t raw = (int16_t)((temp_h << 8) | temp_l);
        float t = (float)raw / 16.0f;

        rt_kprintf("DS18B20 @PA8: %.2f C\r\n", t);
        return 0;
    }
    else
    {
        rt_kprintf("未知子命令。用法见 ds18b20 help\r\n");
        return -1;
    }
}

// 注册命令到 MSH
MSH_CMD_EXPORT(ds18b20, DS18B20 多功能命令: scan/all/read/legacy);
