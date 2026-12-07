//
// Created by fish on 2026/1/9.
//

#pragma once

#include <cstdint>

#include "bsp/uart.h"

namespace rc::dr16 {
    struct keyboard_u {
        uint16_t raw;
        struct {
            uint16_t w : 1, s : 1, a : 1, d : 1, shift : 1, ctrl : 1, q : 1, e : 1,
            r : 1, f : 1, g : 1, z : 1, x : 1, c : 1, v : 1, b : 1;
        } key;
    };
    typedef struct {
        int16_t rc_l[2], rc_r[2];
        int8_t s_l, s_r;
        int16_t mouse_x, mouse_y, mouse_z;
        uint8_t mouse_l, mouse_r;
        keyboard_u keyboard;
        int16_t reserved;
        uint32_t timestamp;
        bool valid; // At least one complete valid frame; use timestamp (ms) for freshness.
    } data_t;

    // Unsynchronized live view; task consumers should use state().
    const data_t *data();
    data_t state();
    // Register once at startup. The UART RX ISR decodes incoming 18-byte IDLE frames.
    void init(bsp_uart_e port);
}
