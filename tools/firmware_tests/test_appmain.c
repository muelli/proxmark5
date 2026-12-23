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
// Commands of a client that ask for more than there is
//-----------------------------------------------------------------------------

#include "fw_test.h"
#define MAX_ADC_HF_VOLTAGE 36300
#define SmartCardRaw smart_card_raw
// fw_test.c has these too
#define g_dbglevel appmain_dbglevel
#define g_trigger appmain_trigger
#define g_tearoff_enabled appmain_tearoff_enabled
#define g_hf_field_active appmain_hf_field_active
#include "../../armsrc/appmain.c"

// what the client gets is read here
static uint32_t s_downloaded = 0;

uint16_t reply_ng_max_data_size(void) { return PM3_CMD_DATA_SIZE; }

int reply_ng(uint16_t cmd, int8_t status, const uint8_t *data, size_t len) {
    fw_reply_status = status;
    Dbhexdump(len, data, false);
    if (cmd == CMD_DOWNLOADED_BIGBUF || cmd == CMD_DOWNLOADED_EML_BIGBUF) {
        s_downloaded += len - sizeof(download_chunk_t);
    }
    return PM3_SUCCESS;
}

static uint32_t download(uint16_t cmd, uint32_t start, uint32_t len) {
    PacketCommandNG packet = {.cmd = cmd, .length = sizeof(download_req_t), .ng = true};
    download_req_t *request = (download_req_t *)packet.data.asBytes;
    request->start_index = start;
    request->bytes = len;
    s_downloaded = 0;
    PacketReceived(&packet);
    return s_downloaded;
}

static void test_download(void) {
    FW_CHECK(download(CMD_DOWNLOAD_BIGBUF, 100, 2000) == 2000);
    FW_CHECK(download(CMD_DOWNLOAD_EML_BIGBUF, 100, 2000) == 2000);
}

static void test_client_download_bigbuf(void) {
    FW_CHECK(download(CMD_DOWNLOAD_BIGBUF, BigBuf_get_size() - 100, 100000) == 100);
}

static void test_client_download_emulator(void) {
    // start and length wrap to 0
    FW_CHECK(download(CMD_DOWNLOAD_EML_BIGBUF, 256, -256) == BigBuf_get_EM_size() - 256);
}

static int s_raw_len = -1;
void smart_card_raw(const smart_card_raw_t *p) {
    s_raw_len = p->len;
}

static void smart_raw(uint16_t len, uint16_t sent) {
    PacketCommandNG packet = {.cmd = CMD_SMART_RAW, .length = sizeof(smart_card_raw_t) + sent, .ng = true};
    ((smart_card_raw_t *)packet.data.asBytes)->len = len;
    PacketReceived(&packet);
}

static void test_smart_raw(void) {
    smart_raw(20, 20);
    FW_CHECK(s_raw_len == 20);
}

static void test_client_smart_raw_long(void) {
    smart_raw(2000, 20);
    FW_CHECK(s_raw_len == -1);
    FW_CHECK(fw_reply_status == PM3_EINVARG);
}

const fw_test_t fw_tests[] = {
    {"download", test_download},
    {"client_download_bigbuf", test_client_download_bigbuf},
    {"client_download_emulator", test_client_download_emulator},
    {"smart_raw", test_smart_raw},
    {"client_smart_raw_long", test_client_smart_raw_long},
    {NULL, NULL}
};
