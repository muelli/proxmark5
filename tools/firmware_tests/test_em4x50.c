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
// EM4x50 simulation, with a reader that asks for words the tag does not have
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "../../armsrc/em4x50.c"

static uint8_t s_bits[128];
static size_t s_bits_len = 0;
static size_t s_bits_pos = 0;

static void reader_byte(uint8_t byte, bool parity) {
    for (int i = 7; i >= 0; i--) {
        s_bits[s_bits_len++] = (byte >> i) & 1;
    }
    if (parity) {
        s_bits[s_bits_len++] = __builtin_parity(byte);
    }
}

static void reader_word(uint32_t word) {
    uint8_t columns = 0;
    for (int i = 3; i >= 0; i--) {
        uint8_t byte = word >> (i * 8);
        reader_byte(byte, true);
        columns ^= byte;
    }
    reader_byte(columns, false);
    s_bits[s_bits_len++] = 0;
}

static void reader_command(uint8_t command) {
    // request to receive: two zeros
    s_bits[s_bits_len++] = 0;
    s_bits[s_bits_len++] = 0;
    reader_byte(command, true);
}

// The simulator waits for a quarter of a bit without a look at the clock when
// it expects a bit. A zero is a pause of the field, a one is none.
static bool reader_clock(void) {
    static uint32_t last = 0, start = 0;
    static bool level = false;
    static uint8_t bit = 1;

    if (fw_ticks - last > EM4X50_T_TAG_QUARTER_PERIOD * CYCLES2TICKS / 2) {
        start = fw_ticks;
        if (s_bits_pos < s_bits_len) {
            bit = s_bits[s_bits_pos++];
        } else {
            bit = 1;
            fw_stop = true;
        }
    }
    last = fw_ticks;
    if (bit == 0 && fw_ticks - start < 2 * EM4X50_T_ZERO_DETECTION * CYCLES2TICKS) {
        return true;
    }
    level = !level;
    return level;
}

static void simulate(void) {
    uint8_t *em = BigBuf_get_EM_addr();
    for (int i = 0; i < EM4X50_NO_WORDS * 4; i++) {
        em[i] = i;
    }
    // first and last word of a read: 1 and 2, nothing is protected
    memset(em + EM4X50_PROTECTION * 4, 0, 4);
    em[EM4X50_CONTROL * 4 + 3] = reflect8(1);
    em[EM4X50_CONTROL * 4 + 2] = reflect8(2);
    em[EM4X50_CONTROL * 4 + 1] = 0;
    em[EM4X50_CONTROL * 4 + 0] = 0;

    const uint32_t password = 0;
    fw_clock = reader_clock;
    em4x50_sim(&password, false);
    FW_CHECK(fw_reply_cmd == CMD_LF_EM4X50_SIM);
    FW_CHECK(s_bits_pos == s_bits_len);
}

static void test_read(void) {
    simulate();
}

static void test_write(void) {
    reader_command(EM4X50_COMMAND_WRITE);
    reader_byte(5, true);
    reader_word(0x11223344);
    simulate();
}

static void test_write_is_stored(void) {
    uint32_t tag[EM4X50_NO_WORDS] = {0};
    reader_byte(5, true);
    reader_word(0x11223344);
    fw_clock = reader_clock;
    int command = EM4X50_COMMAND_WRITE;
    em4x50_handle_commands(&command, tag, false);
    FW_CHECK(command == EM4X50_COMMAND_STANDARD_READ);
    FW_CHECK(tag[5] == reflect32(0x11223344));
}

static void test_selective_read(void) {
    reader_command(EM4X50_COMMAND_SELECTIVE_READ);
    reader_word((33 << 8) | 32);
    simulate();
}

static void test_write_past_end(void) {
    reader_command(EM4X50_COMMAND_WRITE);
    reader_byte(EM4X50_NO_WORDS, true);
    reader_word(0x11223344);
    simulate();
}

static void test_selective_read_past_end(void) {
    reader_command(EM4X50_COMMAND_SELECTIVE_READ);
    reader_word((40 << 8) | 33);
    simulate();
}

// the control word comes from the loaded dump, or from a reader that logged in
static void test_read_past_end(void) {
    uint32_t tag[EM4X50_NO_WORDS] = {0};
    tag[EM4X50_CONTROL] = reflect32((40 << 8) | 33);
    fw_clock = reader_clock;
    int command = EM4X50_COMMAND_STANDARD_READ;
    em4x50_handle_commands(&command, tag, false);
    FW_CHECK(command == PM3_EOPABORTED);
}

const fw_test_t fw_tests[] = {
    {"read", test_read},
    {"write", test_write},
    {"write_is_stored", test_write_is_stored},
    {"selective_read", test_selective_read},
    {"write_past_end", test_write_past_end},
    {"selective_read_past_end", test_selective_read_past_end},
    {"read_past_end", test_read_past_end},
    {NULL, NULL}
};
