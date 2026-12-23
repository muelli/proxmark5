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
// Hitag S simulation and reading, with a reader that sends more than the tag
// expects, and a client that asks for more than the tag has
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "hitag_common.h"

// the tag answers whole frames
static void tag_frame(uint8_t *rx, size_t sizeofrx, size_t *rxlen, uint32_t *resptime, bool ledcontrol, hitag_mod_t modulation, int sof_bits);
#define hitag_reader_receive_frame tag_frame
#include "../../armsrc/hitagS.c"

static uint8_t s_frame[64];
static size_t s_frame_bits = 0;

static void reader_one_frame(void) {
    if (s_frame_bits == 0) {
        fw_stop = true;
        return;
    }
    fw_hitag_send(s_frame, s_frame_bits);
    s_frame_bits = 0;
}

static void simulate(size_t bits) {
    uint8_t *em = BigBuf_get_EM_addr();
    memset(em, 0x5A, HITAGS_MAX_BYTE_SIZE);
    em[HITAGS_CONFIG_PADR * HITAGS_PAGE_SIZE] = 0x02;
    s_frame_bits = bits;
    fw_reader = reader_one_frame;
    set_tracing(true);
    hts_simulate(0, false);
    FW_CHECK(s_frame_bits == 0);
}

static void command(uint8_t cmd, uint8_t page) {
    s_frame[0] = cmd | (page >> 4);
    s_frame[1] = page << 4;
}

static void test_read_page(void) {
    command(HITAGS_READ_PAGE, 8);
    simulate(20);
    FW_CHECK(BigBuf_get_traceLen() > 2 * TRACELOG_HDR_LEN + 4);
}

// four pages
static void test_read_block(void) {
    command(HITAGS_READ_BLOCK, 8);
    simulate(20);
    FW_CHECK(BigBuf_get_traceLen() > 2 * TRACELOG_HDR_LEN + 16);
}

// more bits than the frame buffer has
static void test_long_frame(void) {
    memset(s_frame, 0xFF, sizeof(s_frame));
    simulate(400);
}

static void test_long_frame_of_zeros(void) {
    memset(s_frame, 0x00, sizeof(s_frame));
    simulate(400);
}

// a UID, then a page and its checksum to every command
static void tag_frame(uint8_t *rx, size_t sizeofrx, size_t *rxlen, uint32_t *resptime, bool ledcontrol, hitag_mod_t modulation, int sof_bits) {
    static int answers = 0;
    memcpy(rx, "\x02\x00\x00\x11", 4);
    *rxlen = (answers++ == 0) ? 32 : 40;
}

static void read_tag(uint8_t page, uint8_t count) {
    lf_hitag_data_t payload = {.cmd = HTSF_PLAIN, .mode = HITAGS_UID_REQ_ADV1, .page = page, .page_count = count};
    hts_read(&payload, false);
    FW_CHECK(fw_reply_cmd == CMD_LF_HITAGS_READ);
    FW_CHECK(fw_reply_status == PM3_SUCCESS);
}

static void test_client_read(void) {
    read_tag(0, 0);
    const lf_hts_read_response_t *card = (lf_hts_read_response_t *)fw_reply_data;
    FW_CHECK(card->pages[63][3] == 0x11);
}

static void test_client_read_too_many(void) {
    read_tag(0, 200);
}

const fw_test_t fw_tests[] = {
    {"read_page", test_read_page},
    {"read_block", test_read_block},
    {"long_frame", test_long_frame},
    {"long_frame_of_zeros", test_long_frame_of_zeros},
    {"client_read", test_client_read},
    {"client_read_too_many", test_client_read_too_many},
    {NULL, NULL}
};
