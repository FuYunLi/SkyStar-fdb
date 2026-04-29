# TIMER-EC11 编码器与按键检测例程

本工程演示天空星筑基学习板上 EC11 旋钮编码器的检测方式：

- 使用 `TIM4` 的 `Encoder Mode TI1 and TI2` 读取 A/B 相，并按四倍频计数输出；
- 使用 `PC13` 读取 EC11 按下动作，按下为高电平，并做软件去抖；
- 通过 `USART1` 输出旋转方向、当前位置、单击和长按事件；
- `PB2` 绿色 LED 每 500ms 翻转一次，用来确认程序正在运行。

## 硬件连接

| 功能 | MCU 引脚 | 说明 |
| --- | --- | --- |
| EC11 A 相 | PD12 / TIM4_CH1 | 拨码 BIT6 默认连接到 EC11 |
| EC11 B 相 | PD13 / TIM4_CH2 | 拨码 BIT6 默认连接到 EC11 |
| EC11 按键 | PC13 | 与 KEY3 共用，按下为高电平 |
| 调试串口 | USART1 PA9/PA10 | 115200 8N1 |
| 运行指示灯 | PB2 | 板载绿色 LED |

## 运行前注意

本例程不通过 PCA9555 自动切换复用路径，请手动确认拨码：

- `SW7 BIT6` 保持在 EC11 侧；
- 如果 `SW7 BIT6` 切到电机 2 编码器侧，PD12/PD13 将不会收到 EC11 A/B 相信号。

## 串口输出

打开串口助手，参数设置为 `115200 8N1`。旋转或按下 EC11 后可以看到类似输出：

```text
[0.001] [NO_TAG] Log system initialized
[0.006] [MAIN] Skystar EC11 encoder demo
[0.011] [MAIN] PD12=TIM4_CH1(A), PD13=TIM4_CH2(B), PC13=button
[0.018] [MAIN] TIM4 encoder mode: TI1 and TI2, x4 count output
[0.025] [MAIN] EC11 button active level: high
[0.031] [MAIN] Please keep SW7 BIT6 on EC11 side before running
[2.313] [MAIN] EC11 CW  position:1
[2.318] [MAIN] EC11 CW  position:2
[2.578] [MAIN] EC11 CW  position:3
[2.603] [MAIN] EC11 CW  position:4
[2.978] [MAIN] EC11 CW  position:5
[2.988] [MAIN] EC11 CW  position:6
```

## 方向与灵敏度调整

- 如果顺时针和逆时针方向相反，修改 `Core/Src/main.c` 中的 `EC11_REVERSE_DIRECTION` 为 `1`；
- 本工程默认 `EC11_COUNTS_PER_STEP` 为 `1`，即 TIM4 四倍频计数每变化 1 次就更新位置；
- 如果你希望每个机械段落只输出 1 次位置变化，可以把 `EC11_COUNTS_PER_STEP` 改成该旋钮每格对应的计数数，例如 `4`；
- 按键去抖时间由 `EC11_BUTTON_DEBOUNCE_MS` 控制，默认 `20ms`；
- 长按判定时间由 `EC11_BUTTON_LONG_PRESS_MS` 控制，默认 `800ms`。

## CubeMX 配置要点

如果后续用 STM32CubeMX 重新生成代码，请确认：

1. `TIM4` 选择 `Combined Channels -> Encoder Mode`；
2. `PD12` 配置为 `TIM4_CH1`，`PD13` 配置为 `TIM4_CH2`；
3. `TIM4` 的 `Encoder Mode` 选择 `Encoder Mode TI1 and TI2`，该模式使用 A/B 两相四倍频计数；
4. `IC1 Filter` 和 `IC2 Filter` 可设置为 `10`，用来过滤机械编码器抖动；
5. `PC13` 配置为 `GPIO_Input`，下拉 `Pull-down`，按下为高电平；
6. 保留 `USART1` 异步串口，波特率 `115200`。
