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
// Hitag µ simulation and reading, with long reads
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "hitag_common.h"

// the tag answers whole frames
static void tag_frame(uint8_t *rx, size_t sizeofrx, size_t *rxlen, uint32_t *resptime, bool ledcontrol, hitag_mod_t modulation, int sof_bits);
#define hitag_reader_receive_frame tag_frame
#include "../../armsrc/hitagu.c"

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

static void read_multiple(uint8_t page, uint8_t count) {
    uint8_t flags = HITAGU_FLAG_CRCT | HITAGU_FLAG_ADR;
    uint8_t cmd = HITAGU_CMD_READ_MULTIPLE_BLOCK;
    s_frame_bits = concatbits(s_frame, 0, &flags, 3, 5, false);
    s_frame_bits = concatbits(s_frame, s_frame_bits, &cmd, 2, 6, false);
    s_frame_bits = concatbits(s_frame, s_frame_bits, &page, 0, 8, false);
    s_frame_bits = concatbits(s_frame, s_frame_bits, &count, 0, 8, false);
    memset(BigBuf_get_EM_addr(), 0x5A, HITAGU_UID_SIZE + HITAGU_MAX_BYTE_SIZE);
    fw_reader = reader_one_frame;
    set_tracing(true);
    htu_simulate(0, false);
    FW_CHECK(s_frame_bits == 0);
}

static void test_read_page(void) {
    read_multiple(3, 1);
    FW_CHECK(BigBuf_get_traceLen() > 2 * TRACELOG_HDR_LEN + 6);
}

static void test_read_16_pages(void) {
    read_multiple(0, 16);
    FW_CHECK(BigBuf_get_traceLen() > 2 * TRACELOG_HDR_LEN + 66);
}

// error flag, data, and checksum. The same data for every command: enough for
// UID, system information, config, and one page.
static void tag_frame(uint8_t *rx, size_t sizeofrx, size_t *rxlen, uint32_t *resptime, bool ledcontrol, hitag_mod_t modulation, int sof_bits) {
    static int answers = 0;
    const uint8_t data[6] = {0x00, HITAGU_ICR_8265, 0x33, 0x44, 0x55, 0x66};
    size_t bits = (answers++ == 0) ? 48 : 32;
    size_t len = concatbits(rx, 1, data, 0, bits, false);
    uint16_t crc = Crc16(rx, len, 0, CRC16_POLY_CCITT, false, true);
    *rxlen = concatbits(rx, len, (uint8_t *)&crc, 0, 16, true);
}

static void read_tag(uint8_t page, uint8_t count) {
    lf_hitag_data_t payload = {.cmd = HTUF_82xx, .page = page, .page_count = count};
    htu_read(&payload, false);
    FW_CHECK(fw_reply_cmd == CMD_LF_HITAGU_READ);
}

static void test_client_read(void) {
    read_tag(2, 3);
    FW_CHECK(fw_reply_status == PM3_SUCCESS);
    const lf_htu_read_response_t *card = (lf_htu_read_response_t *)fw_reply_data;
    FW_CHECK(card->pages_reason[2] == 1);
    FW_CHECK(card->pages_reason[3] == 0);
    FW_CHECK(card->pages[2][1] == HITAGU_ICR_8265);
}

// `lf hitag htu rdbl -p 20 -c 0`: all pages from 20 on, of a tag with 15
static void test_client_read_past_end(void) {
    read_tag(20, 0);
}

static void test_client_read_too_many(void) {
    read_tag(0, 200);
}

const fw_test_t fw_tests[] = {
    {"read_page", test_read_page},
    {"read_16_pages", test_read_16_pages},
    {"client_read", test_client_read},
    {"client_read_past_end", test_client_read_past_end},
    {"client_read_too_many", test_client_read_too_many},
    {NULL, NULL}
};
