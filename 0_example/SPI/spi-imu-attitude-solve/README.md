# SPI-IMU-Attitude-Solve 六轴姿态解算例程

该工程基于 ICM-42688 的陀螺仪与加速度计数据，使用 Fusion 库进行姿态解算（无磁力计）。

## 算法来源

- Fusion 仓库：<https://github.com/xioTechnologies/Fusion>
- 本工程使用了 `Fusion/FusionAhrs.c`、`FusionBias.c`、`FusionCompass.c` 与对应头文件。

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
- 上电后会进行陀螺仪零偏校准，校准期间请保持开发板静止。

## 运行行为

上电后程序会：

1. 初始化 SPI2、UART1、GPIO、TIM2。
2. 初始化 ICM-42688，并配置为：加速度 `±4g`、陀螺 `±1000dps`、ODR `500Hz`。
3. 静止采样 500 次陀螺仪数据，计算三轴零偏。
4. 初始化 Fusion AHRS（无磁力计路径）。
5. 启动 TIM2 定时中断，以 `500Hz` 节拍更新一次 IMU 姿态解算。
6. 主循环中以 `20Hz` 左右的速率输出 VOFA+ 曲线数据。

## TIM2 定时器配置

本工程使用 TIM2 作为 IMU 采样节拍。系统时钟配置下，TIM2 输入时钟为 `84MHz`。

在 STM32CubeMX 中配置：

| 参数 | 值 |
| --- | --- |
| Clock Source | Internal Clock |
| Prescaler | 167 |
| Counter Period | 999 |
| Counter Mode | Up |
| Clock Division | No Division |
| TIM2 global interrupt | Enable |

计算关系：

```text
TIM2 计数频率 = 84MHz / (167 + 1) = 500kHz
TIM2 更新频率 = 500kHz / (999 + 1) = 500Hz
```

## VOFA+ 输出格式

串口输出使用 VOFA+ FireWater 文本格式：

```text
channels(roll|pitch|yaw|w|x|y|z|temp):roll,pitch,yaw,qw,qx,qy,qz,temp\n
```

字段说明：

| 通道 | 含义 |
| --- | --- |
| roll | 横滚角，单位：度 |
| pitch | 俯仰角，单位：度 |
| yaw | 偏航角，单位：度 |
| qw | 四元数 w |
| qx | 四元数 x |
| qy | 四元数 y |
| qz | 四元数 z |
| temp | ICM-42688 温度，单位：℃ |

输出示例：

```text
channels:-0.42,-0.37,-29.95,0.9661,-0.0044,-0.0021,-0.2585,21.80
channels:-0.42,-0.37,-29.95,0.9661,-0.0044,-0.0021,-0.2585,21.59
channels:-0.42,-0.37,-29.95,0.9661,-0.0044,-0.0021,-0.2585,21.68
channels:-0.42,-0.37,-29.95,0.9661,-0.0044,-0.0021,-0.2585,21.69
```

## Keil 说明

本工程的 VOFA+ 数据直接通过 `HAL_UART_Transmit` 发送，不依赖 Keil 的 `printf` 重定向。

由于 Fusion 姿态解算和 C 运行时格式化函数的栈占用比基础 SPI 例程更高，Keil 工程的启动文件已将栈调整为 `0x2000`、堆调整为 `0x800`。如果后续用 CubeMX 重新生成工程，请同步保留该设置。
