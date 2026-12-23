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
// EMV simulation and SAM, with a smart card that answers more than was asked
// for or not at all
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "../../armsrc/smartcard.c"
#include "../../armsrc/sam_common.c"
#include "../../armsrc/emvsim.c"

// the smart card: each answer ends with a status word
static int s_answers = 0;
static size_t s_answer_len = 0;
static bool s_more = false;

bool SmartCard_HwSend(smartcard_mode_t mode, const uint8_t *data, uint16_t len) {
    return true;
}

bool SmartCard_HwRecv(uint8_t *dest, uint16_t *destlen, uint32_t wait) {
    if (s_answer_len == 0) {
        return false;
    }
    uint8_t answer[600];
    memset(answer, 0x5A, sizeof(answer));
    answer[s_answer_len - 2] = (s_more && s_answers == 0) ? 0x61 : 0x90;
    answer[s_answer_len - 1] = 0x00;
    s_answers++;
    *destlen = MIN(*destlen, s_answer_len);
    memcpy(dest, answer, *destlen);
    return true;
}

void SmartCard_HwOpen(void) {}

// the reader sends an APDU and answers the request for more time
static int s_step = 0;
static size_t s_apdu_len = 0;

static void send_crc(const uint8_t *data, size_t len) {
    uint8_t frame[MAX_FRAME_SIZE];
    memcpy(frame, data, len);
    AddCrc14A(frame, len);
    fw_reader_send(frame, len + CRC16_SIZE);
}

static void reader(void) {
    const uint8_t select[] = {0x93, 0x70, 0x01, 0x02, 0x03, 0x04, 0x04};
    const uint8_t more_time[] = {0xF2, 0x0E};
    uint8_t apdu[MAX_FRAME_SIZE] = {0x02, 0x00, 0xB2, 0x01, 0x0C};
    apdu[5] = s_apdu_len - 6;
    switch (s_step++) {
        case 0: {
            uint8_t wupa = ISO14443A_CMD_WUPA;
            fw_reader_send(&wupa, 1);
            break;
        }
        case 1:
            send_crc(select, sizeof(select));
            break;
        case 2:
        case 4:
            send_crc(apdu, s_apdu_len);
            break;
        case 3:
        case 5:
            send_crc(more_time, sizeof(more_time));
            break;
        default:
            fw_stop = true;
    }
}

// length of the last answer to the reader
static size_t last_answer_len(void) {
    const uint8_t *trace = BigBuf_get_addr();
    size_t len = 0;
    for (uint32_t pos = 0; pos < BigBuf_get_traceLen();) {
        const tracelog_hdr_t *hdr = (const tracelog_hdr_t *)(trace + pos);
        if (hdr->isResponse) {
            len = hdr->data_len;
        }
        pos += TRACELOG_HDR_LEN + hdr->data_len + TRACELOG_PARITY_LEN(hdr);
    }
    return len;
}

static void emv(size_t apdu_len, size_t answer_len) {
    uint8_t uid[10] = {0x01, 0x02, 0x03, 0x04};
    s_apdu_len = apdu_len;
    s_answer_len = answer_len;
    fw_reader = reader;
    EMVsim(FLAG_MF_1K | FLAG_4B_UID_IN_DATA, 0, uid, 0, 0);
    FW_CHECK(fw_memory_lost == false);
    FW_CHECK(s_step > 6);
}

static void test_emv(void) {
    emv(20, 30);
    // the answer after the length byte, and the CRC
    FW_CHECK(last_answer_len() == 30 + CRC16_SIZE);
}

static void test_emv_long_command(void) {
    emv(MAX_FRAME_SIZE - CRC16_SIZE, 30);
}

static void test_emv_long_answer(void) {
    emv(20, 268);
}

static void test_emv_no_answer(void) {
    emv(20, 0);
}

static void sam(size_t len, bool more, size_t expected) {
    const uint8_t cmd[] = {0xA0, 0xDA, 0x02, 0x63, 0x00};
    uint8_t *answer = BigBuf_calloc(ISO7816_MAX_FRAME);
    uint16_t answer_len = 0;
    s_answer_len = len;
    s_more = more;
    FW_CHECK(sam_rxtx(cmd, sizeof(cmd), answer, &answer_len));
    FW_CHECK(answer_len == expected);
}

static void test_sam(void) {
    sam(30, false, 30);
}

static void test_sam_more(void) {
    sam(30, true, 58);
}

// two answers that do not fit into one buffer
static void test_sam_long_answers(void) {
    sam(268, true, ISO7816_MAX_FRAME);
}

const fw_test_t fw_tests[] = {
    {"emv", test_emv},
    {"emv_long_command", test_emv_long_command},
    {"emv_long_answer", test_emv_long_answer},
    {"emv_no_answer", test_emv_no_answer},
    {"sam", test_sam},
    {"sam_more", test_sam_more},
    {"sam_long_answers", test_sam_long_answers},
    {NULL, NULL}
};
