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
// The key stream attack against a tag that answers every command
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "../../armsrc/hitag2_crack.c"

bool g_logging = true;

static uint8_t s_uid[4] = {0x12, 0x34, 0x56, 0x78};

// The key stream of the tag is all ones, but for one bit that the search for
// the first command needs
static uint8_t key(size_t bit) {
    return bit != 5;
}

int ht2_read_uid(uint8_t *uid, bool ledcontrol, bool send_answer, bool keep_field_up) {
    if (uid != NULL) {
        memcpy(uid, s_uid, sizeof(s_uid));
    }
    return PM3_SUCCESS;
}

// one byte per bit to the tag, eight bits per byte from it
int ht2_tx_rx(uint8_t *tx, size_t txlen, uint8_t *rx, size_t *rxlen, bool ledcontrol, bool keep_field_up) {
    if (rx == NULL) {
        return PM3_SUCCESS;
    }
    // read commands, the second half of each is the first one inverted
    bool page0 = true;
    for (size_t i = 0; i < txlen; i++) {
        uint8_t bit = tx[i] ^ key(i);
        uint8_t other = (i % 10 < 5) ? tx[i + 5] ^ key(i + 5) : tx[i - 5] ^ key(i - 5);
        if (bit == other || (i % 10 < 2 && bit == 0)) {
            return PM3_ERFTRANS;
        }
        page0 = page0 && bit == read_p0_cmd[i % 10];
    }
    for (size_t i = 0; i < 32; i++) {
        uint8_t bit = page0 ? (s_uid[i / 8] >> (7 - i % 8)) & 1 : 0;
        rx[i / 8] = (rx[i / 8] << 1) | (bit ^ key(txlen + i));
    }
    *rxlen = 32;
    return PM3_SUCCESS;
}

static void test_keystream(void) {
    uint8_t nrar[8] = {0};
    ht2_crack2(nrar);
    FW_CHECK(fw_reply_status == PM3_SUCCESS);
    const lf_hitag_crack_response_t *response = (const lf_hitag_crack_response_t *)fw_reply_data;
    FW_CHECK(response->data[0] == 0xFB);
    FW_CHECK(response->data[255] == 0xFF);

    // the same memory again: the key bits are behind the response
    BigBuf_malloc(32);
    const lf_hitag_crack2_t *c2 = (const lf_hitag_crack2_t *)BigBuf_malloc(sizeof(lf_hitag_crack2_t));
    FW_CHECK(c2->keybits[0] == 1);
}

const fw_test_t fw_tests[] = {
    {"keystream", test_keystream},
    {NULL, NULL}
};
