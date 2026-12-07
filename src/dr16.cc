//
// Created by fish on 2026/1/9.
//
#include "rc/dr16.h"

#include <cstring>

#include "bsp/sys.h"
#include "bsp/time.h"

using namespace rc::dr16;

namespace rc::dr16 {
    static data_t data_;
}

namespace {
constexpr size_t dr16_frame_size = 18;

int16_t read_le16(const uint8_t *p) {
    return static_cast<int16_t>(static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8));
}

uint16_t read_u16(const uint8_t *p) {
    return static_cast<uint16_t>(static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8));
}

bool channel_in_range(uint16_t ch) {
    return ch >= 364 && ch <= 1684;
}
}

const data_t *rc::dr16::data() {
    return &data_;
}

data_t rc::dr16::state() {
    const unsigned long state = bsp_sys_enter_critical();
    const data_t copy = data_;
    bsp_sys_exit_critical(state);
    return copy;
}

static void callback(bsp_uart_e, const uint8_t *data, size_t size) {
    /* UART ReceiveToIdle DMA delivers one complete 18-byte DBUS frame per callback. */
    if (data == nullptr || size != dr16_frame_size) return;

    const uint16_t ch0 = static_cast<uint16_t>((data[0] | (data[1] << 8)) & 0x07FFu);
    const uint16_t ch1 = static_cast<uint16_t>(((data[1] >> 3) | (data[2] << 5)) & 0x07FFu);
    const uint16_t ch2 = static_cast<uint16_t>(((data[2] >> 6) | (data[3] << 2) | (data[4] << 10)) & 0x07FFu);
    const uint16_t ch3 = static_cast<uint16_t>(((data[4] >> 1) | (data[5] << 7)) & 0x07FFu);
    const uint8_t s1 = static_cast<uint8_t>((data[5] >> 4) & 0x03u);
    const uint8_t s2 = static_cast<uint8_t>((data[5] >> 6) & 0x03u);
    const uint8_t mouse_l = data[12];
    const uint8_t mouse_r = data[13];
    const uint16_t keyboard = read_u16(data + 14);
    const uint16_t reserved = read_u16(data + 16);

    if (!channel_in_range(ch0) || !channel_in_range(ch1) ||
        !channel_in_range(ch2) || !channel_in_range(ch3) ||
        s1 < 1 || s1 > 3 || s2 < 1 || s2 > 3 ||
        mouse_l > 1 || mouse_r > 1 ||
        (reserved != 0 && !channel_in_range(reserved))) {
        return;
    }

    data_t next = {};
    next.rc_l[0] = static_cast<int16_t>(static_cast<int16_t>(ch2) - 1024);
    next.rc_l[1] = static_cast<int16_t>(static_cast<int16_t>(ch3) - 1024);
    next.rc_r[0] = static_cast<int16_t>(static_cast<int16_t>(ch0) - 1024);
    next.rc_r[1] = static_cast<int16_t>(static_cast<int16_t>(ch1) - 1024);
    next.s_l = static_cast<int8_t>(s2 == 3 ? 0 : s2 == 2 ? -1 : 1);
    next.s_r = static_cast<int8_t>(s1 == 3 ? 0 : s1 == 2 ? -1 : 1);
    next.mouse_x = read_le16(data + 6);
    next.mouse_y = read_le16(data + 8);
    next.mouse_z = read_le16(data + 10);
    next.mouse_l = mouse_l;
    next.mouse_r = mouse_r;
    next.keyboard.raw = keyboard;
    next.keyboard.key.w     = (keyboard >> 0) & 1u;
    next.keyboard.key.s     = (keyboard >> 1) & 1u;
    next.keyboard.key.a     = (keyboard >> 2) & 1u;
    next.keyboard.key.d     = (keyboard >> 3) & 1u;
    next.keyboard.key.shift = (keyboard >> 4) & 1u;
    next.keyboard.key.ctrl  = (keyboard >> 5) & 1u;
    next.keyboard.key.q     = (keyboard >> 6) & 1u;
    next.keyboard.key.e     = (keyboard >> 7) & 1u;
    next.keyboard.key.r     = (keyboard >> 8) & 1u;
    next.keyboard.key.f     = (keyboard >> 9) & 1u;
    next.keyboard.key.g     = (keyboard >> 10) & 1u;
    next.keyboard.key.z     = (keyboard >> 11) & 1u;
    next.keyboard.key.x     = (keyboard >> 12) & 1u;
    next.keyboard.key.c     = (keyboard >> 13) & 1u;
    next.keyboard.key.v     = (keyboard >> 14) & 1u;
    next.keyboard.key.b     = (keyboard >> 15) & 1u;
    next.reserved = reserved == 0 ? 0 : static_cast<int16_t>(1024 - static_cast<int16_t>(reserved));
    next.timestamp = bsp_time_get_ms_isr();
    next.valid = true;

    const unsigned long update_state = bsp_sys_enter_critical();
    data_ = next;
    bsp_sys_exit_critical(update_state);
}

void rc::dr16::init(bsp_uart_e port) {
    BSP_ASSERT(bsp_uart_set_callback(port, callback) == BSP_STATUS_OK);
}
