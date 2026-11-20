### components::rc

- `rc/dr16.h`: 大疆 dt7 遥控器，搭配 dr16 接收机
- `rc/ht10.h`: [HotRC HT-10A](https://www.hotrc.cn/support/8.html) 遥控器，搭配 [SBUS-A](https://www.hotrc.cn/product/30.html) 接收机

在 `bsp_hw_init()` 后调用一次 `rc::dr16::init(port)` 或 `rc::ht10::init(port)`。接收机独占该 UART 的 RX 回调，注册失败会触发初始化断言。
UART 中断在回调内拼接并解码完整帧。每次只保留最近两帧长度的字节（DR16 为 36 字节，HT10 为 50 字节），超出窗口时丢弃最早的字节，帧尾不足一帧的部分留到下一次回调。

任务读取使用 `state()`。`valid` 表示至少解码过一帧完整合法帧，不表示当前在线；
`timestamp` 是最后一帧的接收时间，单位为毫秒，0 也可以是有效时间。
断流或收到非法帧时保留上次状态，应用用无符号时间差判断超时，并决定失联动作。
HT10 的 `status` 保留协议原始状态字节，`valid` 不代替其 failsafe 等状态。
