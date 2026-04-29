# SPI-IMU-ICM42688 六轴原始数据例程

该工程演示天空星筑基学习板上 ICM-42688 的 SPI2 采样，输出原始值与物理值。

## 硬件连接

| 信号 | MCU 引脚 |
| --- | --- |
| SPI2_SCK | PB10 |
| SPI2_MISO | PC2 |
| SPI2_MOSI | PC3 |
| ICM-42688_CS | PE7 |
| 调试串口 | USART1 (PA9/PA10, 115200) |

## 运行前注意

- 该例程不通过 PCA9555 自动切换复用。
- 请手动将 `SW7 BIT3` 拨到 `OFF / SPI2` 位置。

## 运行行为

上电后程序会：

1. 初始化 SPI2、UART1、GPIO。
2. 初始化 ICM-42688（WHO_AM_I 检查、启动 Accel/Gyro）。
3. 配置传感器为：加速度 `±2g`、陀螺 `±250dps`、ODR `200Hz`。
4. 周期打印：
   - 原始数据：`temp_raw / accel_raw / gyro_raw`
   - 物理数据：温度(℃)、加速度(g)、角速度(dps)

