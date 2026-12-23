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
// Hitag 1 and 2: reading, sniffing, and simulation
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "../../armsrc/hitag2.c"

// A Hitag 1 has 64 pages. The first answer is its UID, then one page each.
static void test_hitag1_read(void) {
    uint8_t rx[HITAG_FRAME_LEN] = {0x11, 0x22, 0x33, 0x44};
    uint8_t tx[HITAG_FRAME_LEN] = {0};
    size_t txlen = 0;
    blocknr = 0;
    bCollision = true;
    int answers = 0;
    while (hitag1_plain(rx, 32, tx, &txlen, false)) {
        FW_CHECK(answers++ < 64);
    }
    FW_CHECK(bSuccessful);
    FW_CHECK(memcmp(tag.sectors[1], "\x11\x22\x33\x44", 4) == 0);
}

static void test_sniff_long_answer(void) {
    uint8_t rx[HITAG_FRAME_LEN + 1] = {0};
    size_t rxlen = 0;
    int lastbit = 1, sof = 0;
    bool skip = false;
    // the first edge adds one bit, so that a pair of bits crosses the end
    hitag2_sniff_bit(HITAG_T_TAG_CAPTURE_TWO_HALF, false, rx, sizeof(rx), &rxlen, &lastbit, &skip, &sof);
    for (int i = 0; i < 200; i++) {
        hitag2_sniff_bit(HITAG_T_TAG_CAPTURE_FOUR_HALF, false, rx, sizeof(rx), &rxlen, &lastbit, &skip, &sof);
    }
    FW_CHECK(rxlen <= sizeof(rx) * 8);
}

static void test_receive_long_answer(void) {
    uint8_t rx[HITAG_FRAME_LEN] = {0};
    size_t rxlen = 0;
    uint32_t start = 0;
    fw_reader_gap(300 * T0);
    for (int i = 0; i < 200; i++) {
        fw_reader_gap(HITAG_T_TAG_CAPTURE_FOUR_HALF * T0);
    }
    // two SOF bits leave an odd length, so that a pair of bits crosses the end
    hitag_reader_receive_frame(rx, sizeof(rx), &rxlen, &start, false, MC4K, 2);
    FW_CHECK(rxlen > 100);
    FW_CHECK(rxlen <= sizeof(rx) * 8);
}

// a reader that authenticates, while nothing was sniffed before
static void test_sim_authentication(void) {
    uint8_t rx[HITAG_FRAME_LEN] = {1, 2, 3, 4, 5, 6, 7, 8};
    uint8_t tx[HITAG_FRAME_LEN] = {0};
    size_t txlen = 0;
    // as SimulateHitag2() does
    auth_table_len = 0;
    hitag2_init();
    memcpy(tag.sectors, hitag2_demo_sectors, sizeof(tag.sectors));
    tag.sectors[3][0] |= 0x08;
    hitag2_handle_reader_command(rx, 64, tx, &txlen);
}

static void test_client_replay_nothing(void) {
    const lf_hitag_data_t payload = {.cmd = HT2F_TEST_AUTH_ATTEMPTS};
    ReaderHitag(&payload, false);
    FW_CHECK(fw_reply_cmd == CMD_LF_HITAG_READER);
    FW_CHECK(fw_reply_status != PM3_SUCCESS);
}

const fw_test_t fw_tests[] = {
    {"hitag1_read", test_hitag1_read},
    {"sniff_long_answer", test_sniff_long_answer},
    {"receive_long_answer", test_receive_long_answer},
    {"sim_authentication", test_sim_authentication},
    {"client_replay_nothing", test_client_replay_nothing},
    {NULL, NULL}
};
