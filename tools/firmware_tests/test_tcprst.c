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
// tcprst, with a long NDEF file on the card and a reader with a long command
//-----------------------------------------------------------------------------

#include "fw_standalone.h"
#include "../../armsrc/Standalone/hf_tcprst.c"

static size_t s_ndef_len = 29;
static size_t s_unknown_len = 10;

static void card_apdu(int phase, int n) {
    uint8_t ndef[MAX_FRAME_SIZE] = {0x00, 0x1B, 0xD1};
    const uint8_t ok[] = {0x90, 0x00};
    if (n == 4) {
        card_apdu_answer(n, ndef, s_ndef_len + 2);
    } else {
        card_apdu_answer(n, ok, sizeof(ok));
    }
}

static void reader_frame(int phase, int n) {
    const uint8_t unknown[MAX_FRAME_SIZE] = {0x12, 0x34};
    const uint8_t password[22] = {0x03, 0x00, 0x20, 0x00, 0x01, 0x10};
    if (n == 0) {
        reader_send(unknown, s_unknown_len);
    } else if (n == 1 && phase == 1) {
        reader_send(password, sizeof(password));
    } else if (phase == 3) {
        fw_stop = true;
    }
}

static void run(void) {
    s_atqa[0] = 0x42;
    s_uid_levels = 2;
    RunMod();
    // read, wait for the password, read again, simulate
    FW_CHECK(s_phase == 3);
}

static void test_run(void) {
    run();
}

static void test_card_long_ndef(void) {
    s_ndef_len = 240;
    run();
}

static void test_reader_long_command(void) {
    s_unknown_len = 250;
    run();
}

const fw_test_t fw_tests[] = {
    {"run", test_run},
    {"card_long_ndef", test_card_long_ndef},
    {"reader_long_command", test_reader_long_command},
    {NULL, NULL}
};
