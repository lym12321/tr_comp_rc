//
// Created by fish on 2026/1/25.
//
#include "rc/ht10.h"

#include <cstring>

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

static uint8_t rx_stream[sbus_frame_size * 2];
static size_t rx_size;

static void callback(bsp_uart_e, const uint8_t *data, size_t size) {
    if (data == nullptr || size == 0) return;

    if (size >= sizeof(rx_stream)) {
        data += size - sizeof(rx_stream);
        size = sizeof(rx_stream);
        rx_size = 0;
    } else if (size > sizeof(rx_stream) - rx_size) {
        const size_t keep = sizeof(rx_stream) - size;
        memmove(rx_stream, rx_stream + rx_size - keep, keep);
        rx_size = keep;
    }
    memcpy(rx_stream + rx_size, data, size);
    rx_size += size;

    size_t offset = 0;
    while (offset + sbus_frame_size <= rx_size) {
        const uint8_t *f = rx_stream + offset;
        if (f[0] != sbus_head || f[24] != sbus_end) {
            offset++;
            continue;
        }

        const uint8_t status = f[23];
        if ((status & sbus_flag_failsafe) != 0u) {
            /* Failsafe directly invalidates HT10 output without refreshing online timestamp. */
            const unsigned long update_state = bsp_sys_enter_critical();
            data_t cleared = {};
            cleared.status = status;
            cleared.timestamp = data_.timestamp;
            cleared.valid = false;
            data_ = cleared;
            bsp_sys_exit_critical(update_state);
            offset += sbus_frame_size;
            continue;
        }
        if ((status & sbus_flag_frame_lost) != 0u) {
            /* Retain last valid state and timestamp so application timeout can decide. */
            offset += sbus_frame_size;
            continue;
        }

        const uint16_t r_x = static_cast<uint16_t>((f[1] | (f[2] << 8)) & 0x07FFu);
        const uint16_t r_y = static_cast<uint16_t>(((f[2] >> 3) | (f[3] << 5)) & 0x07FFu);
        const uint16_t l_y = static_cast<uint16_t>(((f[3] >> 6) | (f[4] << 2) | (f[5] << 10)) & 0x07FFu);
        const uint16_t l_x = static_cast<uint16_t>(((f[5] >> 1) | (f[6] << 7)) & 0x07FFu);
        const uint16_t swa = static_cast<uint16_t>(((f[6] >> 4) | (f[7] << 4)) & 0x07FFu);
        const uint16_t swb = static_cast<uint16_t>(((f[7] >> 7) | (f[8] << 1) | (f[9] << 9)) & 0x07FFu);
        const uint16_t swc = static_cast<uint16_t>(((f[9] >> 2) | (f[10] << 6)) & 0x07FFu);
        const uint16_t swd = static_cast<uint16_t>(((f[10] >> 5) | (f[11] << 3)) & 0x07FFu);
        const uint16_t vra = static_cast<uint16_t>((f[12] | (f[13] << 8)) & 0x07FFu);
        const uint16_t vrb = static_cast<uint16_t>(((f[13] >> 3) | (f[14] << 5)) & 0x07FFu);

        if (!channel_in_range(r_x) || !channel_in_range(r_y) ||
            !channel_in_range(l_x) || !channel_in_range(l_y) ||
            !channel_in_range(swa) || !channel_in_range(swb) ||
            !channel_in_range(swc) || !channel_in_range(swd) ||
            !channel_in_range(vra) || !channel_in_range(vrb)) {
            offset++;
            continue;
        }

        data_t next = {};
        next.rc_l[0] = static_cast<int16_t>(static_cast<int16_t>(l_x) - 992);
        next.rc_l[1] = static_cast<int16_t>(static_cast<int16_t>(l_y) - 992);
        next.rc_r[0] = static_cast<int16_t>(static_cast<int16_t>(r_x) - 992);
        next.rc_r[1] = static_cast<int16_t>(static_cast<int16_t>(r_y) - 992);
        next.swa = decode_switch(swa);
        next.swb = decode_switch(swb);
        next.swc = decode_switch(swc);
        next.swd = decode_switch(swd);
        next.vra = static_cast<int16_t>(static_cast<int16_t>(vra) - 992);
        next.vrb = static_cast<int16_t>(static_cast<int16_t>(vrb) - 992);
        next.status = status;
        next.timestamp = bsp_time_get_ms_isr();
        next.valid = true;

        const unsigned long update_state = bsp_sys_enter_critical();
        data_ = next;
        bsp_sys_exit_critical(update_state);
        offset += sbus_frame_size;
    }

    if (offset != 0) {
        rx_size -= offset;
        memmove(rx_stream, rx_stream + offset, rx_size);
    }
}

void rc::ht10::init(bsp_uart_e port) {
    BSP_ASSERT(bsp_uart_set_callback(port, callback) == BSP_STATUS_OK);
}
