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
// MSDSal, with a card whose PDOL is long and a reader with a long command
//-----------------------------------------------------------------------------

#include "fw_standalone.h"
#include "../../armsrc/Standalone/hf_msdsal.c"

static uint8_t s_pdol_len = 3;
static size_t s_unknown_len = 10;

static void card_apdu(int phase, int n) {
    uint8_t select[250] = {0x6F, 0x00, 0x9F, 0x38, s_pdol_len, 0x9F, 0x66, 0x04};
    uint8_t record[25] = {0x70, 0x15, 0x57, 0x13, 0x44, 0x12, 0x34};
    const uint8_t ok[] = {0x90, 0x00};
    switch (n) {
        case 1:
            for (int i = 3; i < s_pdol_len; i++) {
                select[5 + i] = 0x95;
            }
            card_apdu_answer(n, select, 5 + s_pdol_len + 2);
            break;
        case 3:
            card_apdu_answer(n, record, sizeof(record));
            break;
        default:
            card_apdu_answer(n, ok, sizeof(ok));
    }
}

static void reader_frame(int phase, int n) {
    uint8_t unknown[MAX_FRAME_SIZE] = {0x12, 0x34};
    if (n == 0) {
        reader_send(unknown, s_unknown_len);
    } else {
        fw_stop = true;
    }
}

static void test_run(void) {
    const uint8_t expected[] = {0x80, 0xA8, 0x00, 0x00, 0x06, 0x83, 0x04, 0xF6, 0x20, 0xC0, 0x00, 0x00};
    RunMod();
    FW_CHECK(memcmp(ppdol, expected, sizeof(expected)) == 0);
    FW_CHECK(s_phase == 1);
    FW_CHECK(s_step > 3);
}

static void test_card_long_pdol(void) {
    s_pdol_len = 230;
    RunMod();
    FW_CHECK(s_phase == 1);
}

static void test_reader_long_command(void) {
    s_unknown_len = 250;
    RunMod();
    FW_CHECK(s_step > 3);
}

// tags with a long value
static void test_pdol_values(void) {
    const uint8_t pdol[50] = {9, 0x9F, 0x01, 0xFF, 0x9F, 0x02, 0xFF, 0x9F, 0x03, 0xFF};
    FW_CHECK(treatPDOL(pdol) <= sizeof(ppdol));
}

const fw_test_t fw_tests[] = {
    {"run", test_run},
    {"card_long_pdol", test_card_long_pdol},
    {"reader_long_command", test_reader_long_command},
    {"pdol_values", test_pdol_values},
    {NULL, NULL}
};
