# SPI 示例目录

当前目录下包含以下 SPI 相关工程：

1. `spi-w25q128-project`  
   W25Q128 读写与开机计数示例。

2. `spi-imu-icm42688`  
   ICM-42688 六轴原始数据读取示例（RAW + 物理值）。

3. `spi-imu-attitude-solve`  
   ICM-42688 + Fusion 姿态解算示例（输出 Roll/Pitch/Yaw）。

> 提醒：涉及 ICM-42688 的工程，运行前请手动将 `SW7 BIT3` 拨到 `OFF / SPI2`。

