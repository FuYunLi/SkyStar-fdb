# TIMER 例程

这里放置和 STM32 定时器相关的基础例程。

| 工程 | 说明 |
| --- | --- |
| [timer-ec11-encoder-project](./timer-ec11-encoder-project) | 使用 `TIM4` 硬件编码器四倍频模式检测板载 EC11 旋钮 A/B 相，并使用 `PC13` 检测高电平有效的 EC11 按键。 |

## timer-ec11-encoder-project

该工程用于验证天空星筑基学习板上的 EC11：

- `PD12 / TIM4_CH1`：EC11 A 相；
- `PD13 / TIM4_CH2`：EC11 B 相；
- `PC13`：EC11 按下动作，高电平有效，同时也是 KEY3；
- `USART1`：输出旋转方向、当前位置、单击、长按事件；
- `PB2`：运行指示灯。

运行前请手动确认 `SW7 BIT6` 在 EC11 侧，本例程不做 PCA9555 自动切换。
