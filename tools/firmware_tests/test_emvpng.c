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
// EMV simulation without a client. Its answers to a payment terminal have up
// to 103 bytes.
//-----------------------------------------------------------------------------

#include "fw_standalone.h"

// The buffer of the encoder follows the one of the answer. An answer that is too
// long changes while it is encoded, its CRC tells.
static size_t s_longest = 0;

static int send(tag_response_info_t *response) {
    if (response->response_n > 2) {
        FW_CHECK(CheckCrc14A(response->response, response->response_n));
    }
    s_longest = MAX(s_longest, response->response_n);
    return EmSendPrecompiledCmd(response);
}
#define EmSendPrecompiledCmd send

// a click changes to the reading mode
static bool s_click = false;
static int button(void) {
    bool click = s_click;
    s_click = false;
    return click ? BUTTON_SINGLE_CLICK : BUTTON_NO_CLICK;
}
#define BUTTON_HELD(ms) button()

#include "../../armsrc/Standalone/hf_emvpng.c"

static size_t s_unknown_len = 10;
static uint8_t s_pdol_len = 0;

static void card_apdu(int phase, int n) {
    uint8_t select[250] = {0x6F, 0x00, 0x9F, 0x38, s_pdol_len, 0x9F, 0x66, 0x04};
    card_apdu_answer(n, select, 5 + s_pdol_len + 2);
    fw_stop = (n == 3);
}

static void reader_frame(int phase, int n) {
    const uint8_t select_ppse[] = {0x02, 0x00, 0xA4, 0x04, 0x00, 0x0E, 0x32, 0x50, 0x41, 0x59, 0x2E};
    const uint8_t select_visa[] = {0x03, 0x00, 0xA4, 0x04, 0x00, 0x07, 0xA0, 0x00, 0x00, 0x00, 0x03, 0x10, 0x10, 0x00};
    const uint8_t options[] = {0x02, 0x80, 0xA8, 0x00, 0x00, 0x02, 0x83, 0x00, 0x00};
    uint8_t unknown[MAX_FRAME_SIZE] = {0x12, 0x34};
    switch (n) {
        case 0:
            reader_send(unknown, s_unknown_len);
            break;
        case 1:
            reader_send(select_ppse, sizeof(select_ppse));
            break;
        case 2:
            reader_send(select_visa, sizeof(select_visa));
            break;
        case 3:
            reader_send(options, sizeof(options));
            break;
        default:
            fw_stop = true;
    }
}

static void test_run(void) {
    RunMod();
    FW_CHECK(s_longest == 1 + 101 + CRC16_SIZE);
    FW_CHECK(s_step > 6);
}

static void test_reader_long_command(void) {
    s_unknown_len = 250;
    RunMod();
    FW_CHECK(s_step > 6);
}

static void test_card_long_pdol(void) {
    s_click = true;
    s_pdol_len = 230;
    RunMod();
    FW_CHECK(s_step > 4);
}

const fw_test_t fw_tests[] = {
    {"run", test_run},
    {"reader_long_command", test_reader_long_command},
    {"card_long_pdol", test_card_long_pdol},
    {NULL, NULL}
};
