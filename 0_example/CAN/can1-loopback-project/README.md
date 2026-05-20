# CAN1 Loopback 例程

- 引脚：PD0=CAN1_RX，PD1=CAN1_TX。
- 模式：CAN 内部 loopback，不依赖外部 CAN 分析仪即可验证收发流程。
- 行为：每秒发送标准帧 0x123，并从 FIFO0 读回打印。
