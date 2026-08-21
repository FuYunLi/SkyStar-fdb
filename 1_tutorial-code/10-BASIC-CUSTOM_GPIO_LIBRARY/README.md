# 10-BASIC-CUSTOM_GPIO_LIBRARY

《【10】实现自己的 GPIO 库【模仿 HAL 库】》配套案例。

作者：LCKFB-YZH

## 硬件目标

- MCU：STM32F407VET6。
- 天空星核心板 PB2 LED：高电平点亮。
- 筑基学习板 PB8 LED：低电平点亮。
- 复位后保持默认 HSI 时钟，不配置 PLL，不使用硬件浮点。

程序启动后，两颗 LED 同步翻转。由于有效电平相反，PB2 与 PB8 的稳态电平互为反相。

## 三种开发环境

| 目录 | 打开方式 | 工具链 |
| --- | --- | --- |
| `Keil(MDK)` | 打开 `project.uvprojx` | Arm Compiler 6 |
| `EIDE-Project` | 打开 `EIDE-Project.code-workspace` | Arm GNU Toolchain |
| `CLion` | 以 CMake 项目打开目录 | Arm GNU Toolchain + CMake |

三套目录都是可独立复制的完整工程，公共源码内容保持一致。

## 源码分层

```text
Core/
├── Inc/tkx_stm32f407.h
└── Src/main.c
Drivers/
└── TK_GPIO/
    ├── Inc/tk_gpio.h
    └── Src/tk_gpio.c
Bsp/
├── Inc/bsp_led.h
└── Src/bsp_led.c
```

- `tkx_stm32f407.h`：最小芯片寄存器定义。
- `tk_gpio.h/.c`：教学用 GPIO 驱动。
- `bsp_led.h/.c`：PB2、PB8 LED 板级封装。
- `main.c`：双 LED 周期翻转。

## CLion/CMake 构建

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
```

构建产物为 `build/project.elf` 和 `build/project.map`。

## 验证

1. 编译结果无错误、无本章源码警告。
2. Map 文件中能找到 `TK_GPIO_Init`、`BSP_LED_Init` 和 `main`。
3. 下载后两颗 LED 周期翻转。
4. 调试器中 `RCC->AHB1ENR` 的 GPIOBEN 为 1。
5. PB2、PB8 的 `MODER` 字段均为 `01`。
