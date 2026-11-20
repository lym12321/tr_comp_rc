//
// Created by fish on 2026/1/25.
//

#pragma once

#include <cstdint>

#include "bsp/uart.h"

namespace rc::ht10 {
    typedef struct {
        int16_t rc_l[2], rc_r[2];
        int8_t swa, swb, swc, swd;
        int16_t vra, vrb;

        uint8_t status;
        uint32_t timestamp;
        bool valid; // At least one complete frame; use timestamp (ms) for freshness.
    } data_t;

    // Unsynchronized live view; task consumers should use state().
    const data_t *data();
    data_t state();
    // Register once at startup. The UART RX ISR decodes incoming frames.
    void init(bsp_uart_e port);
}
