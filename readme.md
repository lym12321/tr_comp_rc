### components::rc

- `rc/dr16.h`: 大疆 dt7 遥控器，搭配 dr16 接收机
- `rc/ht10.h`: [HotRC HT-10A](https://www.hotrc.cn/support/8.html) 遥控器，搭配 [SBUS-A](https://www.hotrc.cn/product/30.html) 接收机

板级硬件初始化后，调用一次 `rc::dr16::init(port)` 或 `rc::ht10::init(port)`。接收机独占该 UART 的 RX 回调，注册失败会触发初始化断言。

- **DR16**：依赖 UART ReceiveToIdle DMA 每次交付恰好 1 帧（18 字节）；非 18 字节或字段越界帧直接丢弃。
- **HT10（SBUS）**：在回调内按 25 字节帧解码。收到 `FAILSAFE`（`status & 0x08`）时直接将 `valid` 置 `false`、清零通道输出且不刷新 `timestamp`；仅收到 `FRAME_LOST`（`status & 0x04`）时丢弃该帧并保留上次有效状态和 `timestamp`，由应用决定超时阈值。

任务读取使用 `state()`。`valid` 表示当前存在有效解码结果，不代替断流超时判定；
`timestamp` 是最后一帧有效接收时间，单位为毫秒，0 也可以是有效时间。
断流或收到非法帧时保留上次状态，应用用无符号时间差判断超时，并决定失联动作。
