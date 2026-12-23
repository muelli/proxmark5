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
// HID config card simulation, with a table of the client that is out of bounds
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "../../armsrc/secc.c"

static uint8_t s_response[MAX_FRAME_SIZE];

static size_t answer(uint8_t apdu_len, uint8_t resp_len) {
    static hid_apdu_entry_t table[HID_APDU_MAX_ENTRIES];
    hid_apdu_entry_t *last = &table[HID_APDU_MAX_ENTRIES - 1];
    last->apdu_len = apdu_len;
    last->resp_len = resp_len;
    hid_config_card_set_apdu_table(table, HID_APDU_MAX_ENTRIES);

    // zeros match any byte
    const uint8_t command[200] = {0x02};
    tag_response_info_t info = {.response = s_response};
    hid_config_card_handle_iblock(command, sizeof(command), &info);
    return info.response_n;
}

static void test_table(void) {
    FW_CHECK(answer(4, 32) == 1 + 32);
}

static void test_client_long_response(void) {
    FW_CHECK(answer(4, 255) < 32);
}

static void test_client_long_command(void) {
    FW_CHECK(answer(150, 32) < 32);
}

const fw_test_t fw_tests[] = {
    {"table", test_table},
    {"client_long_response", test_client_long_response},
    {"client_long_command", test_client_long_command},
    {NULL, NULL}
};
