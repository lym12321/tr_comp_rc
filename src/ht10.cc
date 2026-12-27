//
// Created by fish on 2026/1/25.
//
#include "rc/ht10.h"

#include "bsp/sys.h"
#include "bsp/time.h"

using namespace rc::ht10;

namespace rc::ht10 {
    static data_t data_;
}

namespace {
constexpr size_t sbus_frame_size = 25;
constexpr uint8_t sbus_head = 0x0Fu;
constexpr uint8_t sbus_end = 0x00u;
constexpr uint8_t sbus_flag_frame_lost = 0x04u;
constexpr uint8_t sbus_flag_failsafe = 0x08u;
constexpr uint16_t sbus_min = 172u;
constexpr uint16_t sbus_max = 1811u;

bool channel_in_range(uint16_t v) {
    return v >= sbus_min && v <= sbus_max;
}

int8_t decode_switch(uint16_t v) {
    if (v < 500u) return 1;
    if (v > 1500u) return -1;
    return 0;
}
}

const data_t *rc::ht10::data() {
    return &data_;
}

data_t rc::ht10::state() {
    const unsigned long state = bsp_sys_enter_critical();
    const data_t copy = data_;
    bsp_sys_exit_critical(state);
    return copy;
}

static void callback(bsp_uart_e, const uint8_t *data, size_t size) {
    if (data == nullptr || size != sbus_frame_size) return;
    if (data[0] != sbus_head || data[24] != sbus_end) return;

    const uint8_t status = data[23];
    if ((status & sbus_flag_failsafe) != 0u) {
        /* Failsafe directly invalidates HT10 output without refreshing online timestamp. */
        data_t cleared = {};
        cleared.status = status;
        const unsigned long state = bsp_sys_enter_critical();
        cleared.timestamp = data_.timestamp;
        data_ = cleared;
        bsp_sys_exit_critical(state);
        return;
    }
    /* FRAME_LOST alone retains the last state and timestamp for the application timeout. */
    if ((status & sbus_flag_frame_lost) != 0u) return;

    const uint16_t r_x = static_cast<uint16_t>((data[1] | (data[2] << 8)) & 0x07FFu);
    const uint16_t r_y = static_cast<uint16_t>(((data[2] >> 3) | (data[3] << 5)) & 0x07FFu);
    const uint16_t l_y = static_cast<uint16_t>(((data[3] >> 6) | (data[4] << 2) | (data[5] << 10)) & 0x07FFu);
    const uint16_t l_x = static_cast<uint16_t>(((data[5] >> 1) | (data[6] << 7)) & 0x07FFu);
    const uint16_t swa = static_cast<uint16_t>(((data[6] >> 4) | (data[7] << 4)) & 0x07FFu);
    const uint16_t swb = static_cast<uint16_t>(((data[7] >> 7) | (data[8] << 1) | (data[9] << 9)) & 0x07FFu);
    const uint16_t swc = static_cast<uint16_t>(((data[9] >> 2) | (data[10] << 6)) & 0x07FFu);
    const uint16_t swd = static_cast<uint16_t>(((data[10] >> 5) | (data[11] << 3)) & 0x07FFu);
    const uint16_t vra = static_cast<uint16_t>((data[12] | (data[13] << 8)) & 0x07FFu);
    const uint16_t vrb = static_cast<uint16_t>(((data[13] >> 3) | (data[14] << 5)) & 0x07FFu);

    if (!channel_in_range(r_x) || !channel_in_range(r_y) ||
        !channel_in_range(l_x) || !channel_in_range(l_y) ||
        !channel_in_range(swa) || !channel_in_range(swb) ||
        !channel_in_range(swc) || !channel_in_range(swd) ||
        !channel_in_range(vra) || !channel_in_range(vrb)) return;

    data_t next = {};
    next.rc_l[0] = static_cast<int16_t>(l_x - 992);
    next.rc_l[1] = static_cast<int16_t>(l_y - 992);
    next.rc_r[0] = static_cast<int16_t>(r_x - 992);
    next.rc_r[1] = static_cast<int16_t>(r_y - 992);
    next.swa = decode_switch(swa);
    next.swb = decode_switch(swb);
    next.swc = decode_switch(swc);
    next.swd = decode_switch(swd);
    next.vra = static_cast<int16_t>(vra - 992);
    next.vrb = static_cast<int16_t>(vrb - 992);
    next.status = status;
    next.timestamp = bsp_time_get_ms_isr();
    next.valid = true;

    const unsigned long update_state = bsp_sys_enter_critical();
    data_ = next;
    bsp_sys_exit_critical(update_state);
}

void rc::ht10::init(bsp_uart_e port) {
    BSP_ASSERT(bsp_uart_set_callback(port, callback) == BSP_STATUS_OK);
}
