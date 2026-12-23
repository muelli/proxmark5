//-----------------------------------------------------------------------------
// Copyright (C) Proxmark3 contributors. See AUTHORS.md for details.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// See LICENSE.txt for the text of the license.
//-----------------------------------------------------------------------------
// LF tags read by the device itself
//-----------------------------------------------------------------------------

#include "fw_test.h"

// a demodulated AWID tag, the format length is up to the tag
static uint8_t s_format = 0;
static int fake_awid(uint8_t *dest, size_t *size, int *wave_start) {
    const int start = 10;
    memset(dest, 0, 200);
    for (int i = 0; i < 8; i++) {
        // three data bits, then their odd parity
        dest[start + 8 + i + i / 3] = (s_format >> (7 - i)) & 1;
    }
    for (int i = 0; i < 22; i++) {
        uint8_t *group = dest + start + 8 + i * 4;
        group[3] = group[0] ^ group[1] ^ group[2] ^ 1;
    }
    *size = 96;
    return start;
}
#define detectAWID fake_awid
static uint32_t fake_ti_sample(void);
#define FPGA_SSC_RX_Value fake_ti_sample
static AT91S_PIO s_pioa;
static AT91S_SSC s_ssc;
#undef AT91C_BASE_PIOA
#undef AT91C_BASE_SSC
#define AT91C_BASE_PIOA (&s_pioa)
#define AT91C_BASE_SSC (&s_ssc)
#include "../../armsrc/lfops.c"

static void watch_awid(uint8_t format) {
    uint32_t high = 0, low = 0;
    s_format = format;
    FW_CHECK(lf_awid_watch(1, &high, &low, false) == PM3_SUCCESS);
}

static void test_awid(void) {
    watch_awid(26);
    watch_awid(37);
}

static void test_awid_short_format(void) {
    watch_awid(0);
}

// a TI tag: a one has 16 cycles of 123.2 kHz, a zero 16 of 134.2 kHz, LSB first
static uint32_t s_ti[1250];
static size_t s_ti_word = 0;
static uint32_t fake_ti_sample(void) {
    return s_ti[s_ti_word++ % ARRAYLEN(s_ti)];
}

static void test_ti(void) {
    // start, data, checksum, and end
    const uint8_t frame[] = {0x7E, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0x00, 0x00, 0x7E, 0x00, 0x00};
    double phase = 0;
    size_t pos = 0;
    for (size_t bit = 0; bit < 17 + sizeof(frame) * 8; bit++) {
        bool one = bit >= 17 && ((frame[(bit - 17) / 8] >> ((bit - 17) % 8)) & 1);
        for (double end = phase + 16; phase < end && pos < ARRAYLEN(s_ti) * 32; pos++) {
            phase += (one ? 123200.0 : 134200.0) / 2000000.0;
            if (phase - (int)phase >= 0.5) {
                s_ti[pos / 32] |= 1u << (31 - pos % 32);
            }
        }
    }
    ReadTItag(false);
    FW_CHECK(s_ti_word == ARRAYLEN(s_ti));
    FW_CHECK(strstr(fw_messages, "Info: Tag data: 1122334455667788") != NULL);
}

// no samples: the position in the buffer never came back to its start
static bool reader_clock(void) {
    static bool high = false;
    high = !high;
    return high;
}

static void test_client_sim_nothing(void) {
    fw_clock = reader_clock;
    FW_CHECK(simulate_tag_low_frequency(0, 0, false, 100000, 0, 0) == PM3_SUCCESS);
}

const fw_test_t fw_tests[] = {
    {"awid", test_awid},
    {"awid_short_format", test_awid_short_format},
    {"ti", test_ti},
    {"client_sim_nothing", test_client_sim_nothing},
    {NULL, NULL}
};
