# 一 本页例程说明

> [!tip]
>
> 如果功能简单就按照芯片外设区分，如果稍微有点难度就按照板载外设来分，预计各个IIC设备要单独做例程。

| 类别                     | 具体工程名及备注(点击可进入对应目录)                         | 工程压缩包(点击可下载到本地)                                 | 编译好的固件（点击可下载到本地）                             |
| ------------------------ | ------------------------------------------------------------ | ------------------------------------------------------------ | ------------------------------------------------------------ |
| **[Factory](./Factory)** | [Factory](./Factory)<br />本工程是天空星筑基学习板的出厂测试例程，能驱动学习板上几乎所有外设，以RT-Thread-5.1.0为基础制作，建议初学者直接下载右边的工程压缩包，使用KEIL-MDK来编译下载，因主要是临时测试用的，所以代码组织方式比较乱，仅供测试使用。 | [fdb-Factory-test.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251228/fdb-Factory-test.zip) | keil armv5 -O2优化 编译出来的:[lckfb-fdb-factory.bin](https://gitee.com/lcsc/fdb/releases/download/attachment-20251228/lckfb-fdb-factory.bin)<br /><br />CLion用arm-none-eabi-gcc的O3编译出来的:[rtthread.bin](https://gitee.com/lcsc/fdb/releases/download/attachment-20251228/rtthread.bin) |
| **[GPIO](./GPIO)**       | [gpio-led-pb2-project](./GPIO/gpio-led-pb2-project)<br />本工程会让PB2，也就是天空星TYPE-C口旁边的绿色LED灯会持续闪烁。 | [gpio-led-pb2-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251228/gpio-led-pb2-project.zip) | [gpio-led-pb2-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251228/gpio-led-pb2-project.hex) |
| \|                       | [gpio-led-pb8-project](./GPIO/gpio-led-pb8-project)<br />本工程会让PB8，也就是天空星筑基学习板左边的绿色LED灯持续闪烁，前提是PB8-LED下面的短接帽还插在上面，这个引脚和2.0寸屏幕的背光是同一个引脚。 | [gpio-led-pb8-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251228/gpio-led-pb8-project.zip) | [gpio-led-pb8-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251228/gpio-led-pb8-project.hex) |
| \|                       | [gpio-relay-pa4-project](./GPIO/gpio-relay-pa4-project)<br />本工程会让天空星·筑基学习板左上角的继电器每5秒进行一次翻转，继电器旁边的红色指示灯会指示继电器状态，同时你也可以实际去测量那三个接线柱。 | [gpio-relay-pa4-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251228/gpio-relay-pa4-project.zip) | [gpio-relay-pa4-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251228/gpio-relay-pa4-project.hex) |
| └                        | [gpio-key-exti-project](./GPIO/gpio-key-exti-project)<br />本工程用于检测 PA0、PE8、PC13 三个板载按键的按下和释放事件，其中 PC13 也是 EC11 按键，高电平有效。 | [gpio-key-exti-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/gpio-key-exti-project.zip) | [gpio-key-exti-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/gpio-key-exti-project.hex) |
| **[ADC](./ADC)**         | [adc-pot-pc0-project](./ADC/adc-pot-pc0-project)<br />本工程读取板载 10K 电位器 `PC0 / ADC1_IN10`，并通过 USART1 输出 ADC 原始值、滤波值和电压。 | [ adc-pot-pc0-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/adc-pot-pc0-project.zip) | [adc-pot-pc0-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/adc-pot-pc0-project.hex) |
| **[HX711](./HX711)**     | [hx711-weight-project](./HX711/hx711-weight-project)<br />本工程使用 `PB0/PB1` 软件时序读取 HX711 原始称重数据，运行前请确认 `SW7 BIT2` 在 HX711 侧。 | [hx711-weight-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/hx711-weight-project.zip) | [ hx711-weight-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/hx711-weight-project.hex) |
| **[BUZZER](./BUZZER)**   | [buzzer-active-pa6-project](./BUZZER/buzzer-active-pa6-project)<br />本工程使用 `PA6` GPIO 控制有源蜂鸣器，运行前请确认 `SW7 BIT4` 在有源蜂鸣器侧。 | [buzzer-active-pa6-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/buzzer-active-pa6-project.zip) | [buzzer-active-pa6-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/buzzer-active-pa6-project.hex) |
| └                        | [buzzer-passive-music-project](./BUZZER/buzzer-passive-music-project)<br />本工程使用 `PA6 / TIM13_CH1` PWM 驱动无源蜂鸣器播放基础音阶，运行前请确认 `SW7 BIT4` 在无源蜂鸣器侧。 | [buzzer-passive-music-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/buzzer-passive-music-project.zip) | [buzzer-passive-music-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/buzzer-passive-music-project.hex) |
| **[RGB](./RGB)**         | [ws2812-onboard-pa3-project](./RGB/ws2812-onboard-pa3-project)<br />本工程使用 `PA3` 驱动板载 3 颗 WS2812 RGB 灯，运行前请确认 `SW7 BIT7` 在板载 RGB 侧。 | [ws2812-onboard-pa3-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/ws2812-onboard-pa3-project.zip) | [ws2812-onboard-pa3-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/ws2812-onboard-pa3-project.hex) |
| **[I2C](./I2C)**         | [i2c-rtc-sd3078-project](./I2C/i2c-rtc-sd3078-project)<br />本工程使用 `BSP/soft_i2c` 软件 I2C 读取板载 SD3078 RTC 时间，不启用 HAL I2C 外设。 | [i2c-rtc-sd3078-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/i2c-rtc-sd3078-project.zip) | [i2c-rtc-sd3078-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/i2c-rtc-sd3078-project.hex) |
| \|                       | [i2c-aht20-temp-humi-project](./I2C/i2c-aht20-temp-humi-project)<br />本工程使用 `BSP/soft_i2c` 软件 I2C 读取 AHT20 温湿度，不启用 HAL I2C 外设。 | [i2c-aht20-temp-humi-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/i2c-aht20-temp-humi-project.zip) | [i2c-aht20-temp-humi-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/i2c-aht20-temp-humi-project.hex) |
| \|                       | [i2c-at24c02-eeprom-project](./I2C/i2c-at24c02-eeprom-project)<br />本工程使用 `BSP/soft_i2c` 软件 I2C 对 AT24C02 EEPROM 进行写入、读回和校验，不启用 HAL I2C 外设。 | [i2c-at24c02-eeprom-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/i2c-at24c02-eeprom-project.zip) | [ i2c-at24c02-eeprom-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/i2c-at24c02-eeprom-project.hex) |
| \|                       | [i2c-ina226-power-monitor-project](./I2C/i2c-ina226-power-monitor-project)<br />本工程使用 `BSP/soft_i2c` 软件 I2C 读取 INA226 电压、电流和功率，不启用 HAL I2C 外设。 | [i2c-ina226-power-monitor-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/i2c-ina226-power-monitor-project.zip) | [i2c-ina226-power-monitor-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/i2c-ina226-power-monitor-project.hex) |
| └                        | [i2c-pca9555-led-project](./I2C/i2c-pca9555-led-project)<br />本工程使用 `BSP/soft_i2c` 软件 I2C 控制 PCA9555 IO1 白色 LED 跑马灯，不启用 HAL I2C 外设。 | [i2c-pca9555-led-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/i2c-pca9555-led-project.zip) | [ i2c-pca9555-led-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/i2c-pca9555-led-project.hex) |
| **[PWM](./PWM)**         | [pwm-servo-pb14-project](./PWM/pwm-servo-pb14-project)<br />本工程会让接在板子上部分舵机接口的PB14接口控制舵机来回摆动 | [pwm-servo-pb14-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/pwm-servo-pb14-project.zip) | [pwm-servo-pb14-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/pwm-servo-pb14-project.hex) |
| \|                       | [pwm-servo-pb15-project](./PWM/pwm-servo-pb15-project)<br />本工程会让接在板子上部分舵机接口的PB15接口控制舵机来回摆动 | [pwm-servo-pb15-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/pwm-servo-pb15-project.zip) | [pwm-servo-pb15-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/pwm-servo-pb15-project.hex) |
| └                        | [pwm-dual-servo-pb14-pb15-project](./PWM/pwm-dual-servo-pb14-pb15-project)<br />本工程使用 PB14/PB15 输出双路舵机 PWM 信号。 | [pwm-dual-servo-pb14-pb15-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/pwm-dual-servo-pb14-pb15-project.zip) | [pwm-dual-servo-pb14-pb15-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/pwm-dual-servo-pb14-pb15-project.hex) |
| **[UART](./UART)**       | [uart1-printf-project](./UART/uart1-printf-project)<br />本工程编译并下载至天空星后，在排针调试口那里的串口1会持续发送串口数据，同时天空星TYPE-C口旁边的绿色LED灯会持续闪烁。 | [uart1-printf-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251227/uart1-printf-project.zip) | [uart1-printf-projec.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251227/uart1-printf-projec.hex) |
| └                        | [uart2-external-echo-project](./UART/uart2-external-echo-project)<br />本工程使用 PD5/PD6 的 USART2 外部排针进行串口回显测试。 | [uart2-external-echo-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/uart2-external-echo-project.zip) | [uart2-external-echo-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/uart2-external-echo-project.hex) |
| **[CAN](./CAN)**         | [can1-loopback-project](./CAN/can1-loopback-project)<br />本工程使用 CAN1 内部 loopback 模式进行自发自收测试。 | [ can1-loopback-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/can1-loopback-project.zip) | [can1-loopback-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/can1-loopback-project.hex) |
| **[RS485](./RS485)**     | [rs485-usart3-echo-project](./RS485/rs485-usart3-echo-project)<br />本工程使用 `USART3` 和 `PD15` 收发方向控制实现隔离 RS485 回显测试。 | [rs485-usart3-echo-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/rs485-usart3-echo-project.zip) | [rs485-usart3-echo-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/rs485-usart3-echo-project.hex) |
| **[MOTOR](./MOTOR)**     | [dc-motor1-encoder-speed-project](./MOTOR/dc-motor1-encoder-speed-project)<br />本工程使用 TIM9 PWM 驱动直流电机 1，并使用 TIM3 编码器模式读取电机 1 编码器增量。 | [dc-motor1-encoder-speed-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/dc-motor1-encoder-speed-project.zip) | [dc-motor1-encoder-speed-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/dc-motor1-encoder-speed-project.hex) |
| **[LCD](./LCD)**         | [ lcd-2-0-display-project ](./LCD/lcd-2-0-display-project )<br />本工程需要搭配立创开发板的2.0寸屏幕扩展板来使用，只有显示功能，SPI+DMA，背光采用PWM控制 ，运行一个小demo后就会开始循环刷屏。 | [lcd-2-0-display-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251228/lcd-2-0-display-project.zip) | [lcd-2-0-display-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251228/lcd-2-0-display-project.hex)<br /> |
| \|                       | [ lcd-2-0-lvgl-8-3-bench-touch-project ](./LCD/**lcd-2-0-lvgl-8-3-bench-touch-project**  )<br />本工程需要搭配立创开发板的2.0寸屏幕扩展板来使用，移植好了LVGL8.3，对接了触摸，烧录即可运行LVGL8.3的benchmark。 | [ lcd-2-0-lvgl-8-3-bench-touch-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/lcd-2-0-lvgl-8-3-bench-touch-project.zip) | [lcd-2-0-lvgl-8-3-bench-touch-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/lcd-2-0-lvgl-8-3-bench-touch-project.hex) |
| └                        | [ lcd-2-0-lvgl-8-3-ui-ap3216c-touch-project](./LCD/lcd-2-0-lvgl-8-3-ui-ap3216c-touch-project  )<br />本工程是2.0寸屏幕扩展板的综合案例，三个案件，屏幕，触摸，ap3216c，屏幕背光均能正常显示使用。 | [ lcd-2-0-lvgl-8-3-ui-ap3216c-touch-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/lcd-2-0-lvgl-8-3-ui-ap3216c-touch-project.zip) | [lcd-2-0-lvgl-8-3-ui-ap3216c-touch-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/lcd-2-0-lvgl-8-3-ui-ap3216c-touch-project.hex) |
| **[SPI](./SPI)**         | [spi-w25q128-project](./SPI/spi-w25q128-project)<br />本工程是板载 W25Q128 SPI Flash 读写例程，包含 JEDEC ID 读取、扇区擦写、回读校验，以及掉电保存的开机计数功能。运行前请按工程 README 手动确认 `SW7 BIT3` 为 `OFF / SPI2`。 | [ spi-w25q128-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/spi-w25q128-project.zip) | [ spi-w25q128-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/spi-w25q128-project.hex) |
| \|                       | [spi-imu-icm42688](./SPI/spi-imu-icm42688)<br />本工程是板载 ICM-42688 六轴 IMU 原始数据例程，通过 SPI2 读取温度、加速度、陀螺仪数据，并通过 USART1 输出 RAW 数据和换算后的物理量。 | [ spi-imu-icm42688.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/spi-imu-icm42688.zip) | [ spi-imu-icm42688.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/spi-imu-icm42688.hex) |
| └                        | [spi-imu-attitude-solve](./SPI/spi-imu-attitude-solve)<br />本工程是基于 ICM-42688 和 Fusion 库的六轴姿态解算例程。使用 TIM2 产生 `500Hz` 采样节拍，开机进行陀螺仪零偏校准，并按 VOFA+ `channels:` 格式输出 Roll、Pitch、Yaw、四元数和温度。 | [ spi-imu-attitude-solve.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/spi-imu-attitude-solve.zip) | [ spi-imu-attitude-solve.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/spi-imu-attitude-solve.hex) |
| **[TIMER](./TIMER)**     | [timer-ec11-encoder-project](./TIMER/timer-ec11-encoder-project)<br />本工程使用 TIM4 硬件编码器四倍频模式检测板载 EC11 旋钮 A/B 相，并使用 PC13 检测高电平有效的 EC11 按键单击、释放和长按事件。运行前请手动确认 `SW7 BIT6` 在 EC11 侧。 | [ timer-ec11-encoder-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/timer-ec11-encoder-project.zip) | [timer-ec11-encoder-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20251230/timer-ec11-encoder-project.hex) |
| **[STEPPER](./STEPPER)** | [stepper-tmc2209-pulse-project](./STEPPER/stepper-tmc2209-pulse-project)<br />本工程使用 PA15/PD4/PD7 驱动板载 TMC2209 步进电机。 | [stepper-tmc2209-pulse-project.zip](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/stepper-tmc2209-pulse-project.zip) | [stepper-tmc2209-pulse-project.hex](https://gitee.com/lcsc/fdb/releases/download/attachment-20260520/stepper-tmc2209-pulse-project.hex) |
|                          |                                                              |                                                              |                                                              |





# 二 例程使用说明

> [!NOTE] 
>
> 以[uart1-printf-project](./UART/uart1-printf-project)工程为演示案例进行下述操作。

## 2.1 获取工程文件并进行编译（三选一）

> [!TIP]
>
> **这里提供的三种方式，不是要你每个都下载一遍，选择你喜欢的方式，其中一个即可，如果是初学者，那我建议你直接下载工程的压缩包(2.1.3小节所述)就行。**
>
> 一定要注意不要有中文路径，否则可能会出现奇奇怪怪的问题。

### 2.1.1 用GIT命令获取整个仓库，然后找到对应的例程目录

```shell
git clone https://gitee.com/lcsc/fdb.git
```

![下载仓库](../99_docs/images/2025-12-27_17-38-03.png)

### 2.1.2 直接下载整个仓库，然后找到对应的例程目录

![下载仓库](../99_docs/images/2025-12-27_17-33-33.png)

![下载仓库](../99_docs/images/1766828173143.png)

### 2.1.3  点击上面的【本页例程说明】下载对应工程的压缩包

> [!tip]
>
> 下载到本地后记得解压

链接：[https://gitee.com/lcsc/fdb/tree/master/0_example](https://gitee.com/lcsc/fdb/tree/master/0_example)

![](../99_docs/images/2025-12-28_11-36-10.png)



这个下载下来的就是单独的工程，避免因为git管理等造成的文件缺失。

## 2.2 编译下载

> [!warning]
>
> 进行该步的前提是你已经正确安装好软件并配置好了相关编译工具。

### 2.2.1 KEIL MDK

1. 找到对应例程的文件夹，这里我们就去找`0_example\UART\uart1-printf-project`文件夹。
2. 进入`MDK-ARM`目录，双击`project.uvprojx`唤醒KEIL MDK来打开工程。
3. 进行全编译，确认可以正常编译后，用立创·DAPLink仿真器把刚编译好的固件下载到天空星开发板上面。要提前确定此时你的调试器已经正常连接至天空星和电脑，进入debug页面查看是否正常。

【动图演示】：

![下载仓库](../99_docs/images/20251228094239_rec_.gif)

### 2.2.2 VS Code + EIDE

1. 找到对应例程的文件夹，这里我们就去找`0_example\UART\uart1-printf-project`文件夹。
2. 双击`EIDE-Project.code-workspace`(可能以后会改成对应的工程名，记得是code-workspace后缀就行了)唤醒**VSCODE+EIDE**插件来打开工程。记得要选择信任该文件夹才能加载EIDE插件。
3. 进行编译(build)，根据你自己所连接的调试器选择对应下载工具，然后点击下载。这里演示了用`probe-rs`和openocd的下载过程.

【动图演示】：

![](../99_docs/images/20251228110151_rec_.gif)

### 2.2.3 CLion

1. 找到对应例程的文件夹，这里我们就去找`0_example\UART\uart1-printf-project`文件夹。
2. 右键选择 `Open Folder as CLion Project` 用**CLion**打开工程。
3. 选择CMake配置文件，将编译器设置为ARM编译器，在配置中添加**OpenOcd 下载并运行**的选项(先找到当前编译固件的文件夹路径然后再添加)，面板文件用工程自带的`lckfb-skystar.cfg`，默认是用DAPLink仿真器来下载的，你也可以修改这个cfg文件后用stlink或者jlink来进行下载。
4. 点击构建并进行下载。

【动图演示】：

![](../99_docs/images/20251228112611_rec_.gif)

### 2.2.4 通过立创DAPLink仿真器模拟出来的U盘直接烧录固件

> [!TIP]
>
> 该项【不需要你自行编译】，直接下载仓库中编译好的固件即可。立创DAPLink就是为了天空星筑基学习板而推出的，所以其固件内部有天空星STM32F4系列的下载算法，只需要拖动**hex**或者**bin**文件到立创DAPLink虚拟 出来的U盘即可下载到天空星里面。

![](../99_docs/images/2025-12-28_11-41-15.png)



1. 提前将天空星和立创DAPLink仿真器接好，连接至电脑，此时会出现一个名为`LC DAPLINK`的虚拟U盘。

2. 将这个hex文件下载至本地电脑后，复制到`LC DAPLINK`这个虚拟U盘中。
3. 速度会比较慢，请耐心等待，下载成功后，DAPLink的虚拟U盘会弹出然后重新在`此电脑`中显示出来。

![](../99_docs/images/20251228114553_rec_.gif)



## 2.3 查看效果

本文档举例用的工程为 `uart1-printf-project`，按照2.2章节 **编译下载** 成功把程序下载到天空星之后，板载的LED绿灯会持续闪烁，从串口1（115200波特率）也能看到正常持续发送数据，如下图所示：

> [!warning]
>
> 其他工程请以对应工程说明为准，本页只对 `uart1-printf-project`举例说明。

![](../99_docs/images/2025-12-28_11-52-34.png)
