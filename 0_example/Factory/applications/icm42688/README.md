# ICM-42688 SPI 示例（RT-Thread 5.1.0 / STM32F407）

本示例提供 ICM-42688 通过 SPI 的最小读数流程：
- 设备软复位 + WHO_AM_I 检查
- 使能加速度计和陀螺仪
- 连续读取 温度/加速度/陀螺仪 原始数据

## 目录结构
- components/icm42688/
  - icm42688.h / icm42688.c           驱动骨架
  - icm42688_config.h                 配置（SPI 总线名、设备名、CS 引脚、SPI 频率）
  - SConscript
- applications/icm42688_demo.c        读取线程，周期性打印原始值

## 连接与配置
- 默认 SPI 总线名：`spi1`
- 默认 CS 引脚：PB12（可在 icm42688_config.h 修改）
- 请在 `menuconfig -> Hardware Drivers Config -> On-chip Peripheral` 中使能：
  - SPI1 控制器
  - PIN 设备（用于 CS 引脚）
- 确保 SPI SCK/MISO/MOSI 与 ICM-42688 的 SCL/SDA（SPI 模式下对应 SCK/SDI/SDO）正确连接，并提供 3.3V 电源和地。
- 可将 ICM-42688 的 nCS 连接到 PB12；若使用其它引脚，请修改 icm42688_config.h。

## 编译与运行
- 将 components/icm42688 目录加入工程，执行构建。
- 下载运行后，串口会看到类似输出：
  ```
  [I/icm42688] attach icm42688 on spi1 with cs 44 ok
  [I/icm42688] spi configured: mode0, 5000000 Hz
  [I/icm42688] WHO_AM_I=0x47
  [icm] init ok, start reading...
  T:xxx, A:[ax ay az], G:[gx gy gz]
  ...
  ```

## 注意事项
- 本示例寄存器地址和最小初始化流程按 ICM-42688 常见配置给出，若你的芯片为 ICM-42688P/其它变体，请参考 TDK 官方数据手册确认寄存器与复位/上电时序。
- 若需要设置 ODR、量程、滤波、FIFO、DRDY 中断等，请在 `icm42688_init` 中补充相关寄存器写入。
- SPI 频率可根据线长与信号质量调整，起步 1~5MHz 较稳妥。
- 如果 WHO_AM_I 不是 0x47，请检查：
  - 供电是否稳定、I2C/SPI 接线是否正确（SPI 下 AD0/SDO 的上拉/下拉会影响地址与状态）
  - SPI 模式（Mode 0）与时序
  - 片选是否正确拉低