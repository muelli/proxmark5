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
// MIFARE commands, with a card that answers more than was asked for
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "../../armsrc/mifarecmd.c"

static size_t s_answer_len = 0;

static void card_answer(void) {
    uint8_t answer[MAX_FRAME_SIZE] = {0};
    memset(answer, 0x5A, sizeof(answer));
    fw_card_send(answer, s_answer_len);
}

static void read_block(size_t answer_len) {
    uint8_t answer[MAX_FRAME_SIZE] = {0};
    s_answer_len = answer_len;
    fw_card = card_answer;
    iso14443a_setup(FPGA_HF_ISO14443A_READER_LISTEN);
    uint16_t len = mifare_sendcmd_short(NULL, CRYPT_NONE, ISO14443A_CMD_READBLOCK, 0, answer, sizeof(answer), NULL, NULL);
    FW_CHECK(len == answer_len);
}

static void test_read_block(void) {
    read_block(18);
}

static void test_read_long_answer(void) {
    read_block(200);
}

static int s_step = 0;
static void card_ultralight(void) {
    const uint8_t atqa[] = {0x44, 0x00};
    const uint8_t pages[18] = {0x04};
    if (s_step++ == 0) {
        fw_card_send(atqa, sizeof(atqa));
    } else {
        fw_card_send(pages, sizeof(pages));
    }
}

static void test_ultralight_fast_read(void) {
    fw_card = card_ultralight;
    iso14443a_setup(FPGA_HF_ISO14443A_READER_LISTEN);
    FW_CHECK(MifareUFastRead0() == 1);
}

const fw_test_t fw_tests[] = {
    {"read_block", test_read_block},
    {"read_long_answer", test_read_long_answer},
    {"ultralight_fast_read", test_ultralight_fast_read},
    {NULL, NULL}
};
