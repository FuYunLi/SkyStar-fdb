# RS485 USART3 回显例程

- 引脚：`PD8=USART3_TX`，`PD9=USART3_RX`，`PD15=RS485_DE`。
- 波特率：115200 8N1。
- 行为：收到 1 字节后切换发送方向并原样回显。
