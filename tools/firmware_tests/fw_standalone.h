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
// The standalone modes that read a card and then simulate it. The mode calls
// iso14443a_setup() before each part: that starts the next phase of the test.
//-----------------------------------------------------------------------------

#ifndef FW_STANDALONE_H__
#define FW_STANDALONE_H__

#include "fw_test.h"
#include "BigBuf.h"
#include "iso14443a.h"
#include "mifare.h"
#include "protocols.h"
#include "fpga_apis.h"
#include "util.h"
#include "crc16.h"

// supplied by the test: the answer to APDU n, and frame n after the selection
static void card_apdu(int phase, int n);
static void reader_frame(int phase, int n);

// the card that is read
static uint8_t s_sak = 0x20;
static uint8_t s_atqa[2] = {0x04, 0x00};
static int s_uid_levels = 1;

static int s_phase = -1;
static int s_step = 0;

void StandAloneMode(void) {}

static void card_answer(const uint8_t *data, size_t len) {
    uint8_t frame[MAX_FRAME_SIZE];
    memcpy(frame, data, len);
    AddCrc14A(frame, len);
    fw_card_send(frame, len + CRC16_SIZE);
}

// the answer to an APDU, `len` includes the status word
static void card_apdu_answer(int n, const uint8_t *data, size_t len) {
    uint8_t frame[MAX_FRAME_SIZE] = {0x02 | (n & 1)};
    memcpy(frame + 1, data, len);
    card_answer(frame, len + 1);
}

static void card(void) {
    const uint8_t uid[2][5] = {{0x01, 0x02, 0x03, 0x04, 0x04}, {0x88, 0x02, 0x03, 0x04, 0x8D}};
    const uint8_t ats[] = {0x05, 0x78, 0x80, 0x70, 0x02};
    const uint8_t incomplete = 0x04;
    int step = s_step++;
    if (step == 0) {
        fw_card_send(s_atqa, sizeof(s_atqa));
    } else if (step == 2 * s_uid_levels - 1) {
        fw_card_send(uid[0], sizeof(uid[0]));
    } else if (step == 2 * s_uid_levels) {
        card_answer(&s_sak, 1);
    } else if (step == 1) {
        fw_card_send(uid[1], sizeof(uid[1]));
    } else if (step == 2) {
        card_answer(&incomplete, 1);
    } else if (step == 2 * s_uid_levels + 1) {
        card_answer(ats, sizeof(ats));
    } else {
        card_apdu(s_phase, step - 2 * s_uid_levels - 2);
    }
}

static void reader_send(const uint8_t *data, size_t len) {
    uint8_t frame[MAX_FRAME_SIZE];
    memcpy(frame, data, len);
    AddCrc14A(frame, len);
    fw_reader_send(frame, len + CRC16_SIZE);
}

static void reader(void) {
    const uint8_t wupa = ISO14443A_CMD_WUPA;
    const uint8_t select[] = {0x93, 0x70, 0x01, 0x02, 0x03, 0x04, 0x04};
    int step = s_step++;
    if (step == 0) {
        fw_reader_send(&wupa, 1);
    } else if (step == 1) {
        reader_send(select, sizeof(select));
    } else {
        reader_frame(s_phase, step - 2);
    }
}

static void setup(uint8_t mode) {
    iso14443a_setup(mode);
    bool is_reader = (mode == FPGA_HF_ISO14443A_READER_MOD);
    fw_card = is_reader ? card : NULL;
    fw_reader = is_reader ? NULL : reader;
    s_step = 0;
    s_phase++;
}
#define iso14443a_setup setup

#endif // FW_STANDALONE_H__
