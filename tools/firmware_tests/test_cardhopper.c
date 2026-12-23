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
// CardHopper, with an ATS and a UID that are longer than the buffers
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "pm3_cmd.h"
#include "usart.h"

// what the other side of the relay sent
static uint8_t s_relay[1024];
static size_t s_relay_len = 0;
static size_t s_relay_pos = 0;

uint16_t usart_rxdata_available(void) { return s_relay_pos < s_relay_len; }

uint32_t usart_read_ng(uint8_t *data, size_t len) {
    len = MIN(len, s_relay_len - s_relay_pos);
    memcpy(data, s_relay + s_relay_pos, len);
    s_relay_pos += len;
    return len;
}

int usart_writebuffer_sync(const uint8_t *data, size_t len) { return PM3_SUCCESS; }

void StandAloneMode(void) {}

#include "../../armsrc/Standalone/hf_cardhopper.c"

static void test_ats(void) {
    packet_t ats = {.len = 6, .dat = {0x06, 0x78, 0x80, 0x70, 0x02, 0x55}};
    const uint8_t cooked[] = {0x06, 0x78, 0x80, 0x80, 0x02, 0x55};
    cook_ats(&ats, 8, 0);
    FW_CHECK(ats.len == sizeof(cooked));
    FW_CHECK(memcmp(ats.dat, cooked, sizeof(cooked)) == 0);
}

// three bytes are added to one without the optional bytes
static void test_card_long_ats(void) {
    uint8_t received[MAX_FRAME_SIZE] = {ISO14443A_CMD_RATS};
    uint8_t parity[MAX_PARITY_SIZE] = {0};
    iso14443a_setup(FPGA_HF_ISO14443A_TAGSIM_LISTEN);
    Uart14aInit(received, sizeof(received), parity);
    GetUart14a()->len = 4;
    for (int len = 240; len <= MAX_FRAME_SIZE - 2; len++) {
        packet_t ats = {.len = len, .dat = {len, 0x08}};
        cook_ats(&ats, 8, 0);
        reply_with_packet(&ats);
    }
}

static void relay(size_t len) {
    s_relay[s_relay_len] = len;
    s_relay_len += 1 + len;
}

static void uid(size_t len) {
    uint8_t tag_type;
    uint16_t flags = 0;
    uint8_t data[10] = {0};
    packet_t ats = {0};
    relay(1);
    relay(2);
    relay(len);
    relay(1);
    prepare_emulation(&tag_type, &flags, data, &ats);
    FW_CHECK(s_relay_pos == s_relay_len);
}

static void test_uid(void) {
    uid(7);
}

static void test_relay_long_uid(void) {
    uid(200);
}

const fw_test_t fw_tests[] = {
    {"ats", test_ats},
    {"card_long_ats", test_card_long_ats},
    {"uid", test_uid},
    {"relay_long_uid", test_relay_long_uid},
    {NULL, NULL}
};
