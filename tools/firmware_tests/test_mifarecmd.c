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

// Commands that need the FPGA image, with no card in the field. Their buffers
// have to be allocated after it was loaded.

static uint8_t s_zeros[255] = {0};

static void test_ident_first(void) {
    MifareCIdent(true, 0, s_zeros);
    FW_CHECK(fw_memory_lost == false);
}

static void test_gen3_uid_first(void) {
    MifareGen3UID(7, s_zeros);
    FW_CHECK(fw_memory_lost == false);
}

static void test_gen3_block_first(void) {
    MifareGen3Blk(16, s_zeros);
    FW_CHECK(fw_memory_lost == false);
}

static void test_gen4_read_first(void) {
    MifareG4ReadBlk(0, s_zeros, MAGIC_INIT | MAGIC_OFF);
    FW_CHECK(fw_memory_lost == false);
}

static void test_gen4_write_first(void) {
    MifareG4WriteBlk(0, s_zeros, s_zeros, MAGIC_INIT | MAGIC_OFF);
    FW_CHECK(fw_memory_lost == false);
}

static void test_setmod_first(void) {
    MifareSetMod(s_zeros);
    FW_CHECK(fw_memory_lost == false);
}

static void test_client_gen3_block_long(void) {
    MifareGen3Blk(255, s_zeros);
    FW_CHECK(fw_reply_status == PM3_EINVARG);
}

static void test_client_many_sectors(void) {
    static uint8_t request[sizeof(mf_chkkeys_fast_t) + 6] = {0};
    mf_chkkeys_fast_t *payload = (mf_chkkeys_fast_t *)request;
    payload->sectorcnt = 127;
    payload->first_chunk = 1;
    payload->last_chunk = 1;
    payload->strategy = 1;
    payload->key_count = 1;
    fw_stop = true;
    MifareChkKeys_fast(payload);
    FW_CHECK(fw_reply_status == PM3_EINVARG);
}

const fw_test_t fw_tests[] = {
    {"read_block", test_read_block},
    {"read_long_answer", test_read_long_answer},
    {"ultralight_fast_read", test_ultralight_fast_read},
    {"ident_first", test_ident_first},
    {"gen3_uid_first", test_gen3_uid_first},
    {"gen3_block_first", test_gen3_block_first},
    {"gen4_read_first", test_gen4_read_first},
    {"gen4_write_first", test_gen4_write_first},
    {"setmod_first", test_setmod_first},
    {"client_gen3_block_long", test_client_gen3_block_long},
    {"client_many_sectors", test_client_many_sectors},
    {NULL, NULL}
};
