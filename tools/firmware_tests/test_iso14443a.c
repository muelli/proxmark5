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
// Card selection and tag simulation, with a card or a reader that does not
// keep to ISO14443-A
//-----------------------------------------------------------------------------

#include <stdlib.h>
#include "fw_test.h"
#include "../../armsrc/iso14443a.c"

static int s_answers = 0;

static void send_uid_part(void) {
    uint8_t uid[5] = {0x88, 0x04, 0x11, 0x22};
    uid[3] += s_answers;
    uid[4] = uid[0] ^ uid[1] ^ uid[2] ^ uid[3];
    fw_card_send(uid, sizeof(uid));
}

static void send_sak(uint8_t sak) {
    uint8_t answer[3] = {sak};
    AddCrc14A(answer, 1);
    fw_card_send(answer, sizeof(answer));
}

static void send_atqa(void) {
    const uint8_t atqa[2] = {0x44, 0x01};
    fw_card_send(atqa, sizeof(atqa));
}

// ATQA, then UID part and SAK in turn. Complete at cascade level s_levels.
static int s_levels = 0;
static void card_with_levels(void) {
    int step = s_answers++;
    if (step == 0) {
        send_atqa();
    } else if (step % 2 == 1) {
        send_uid_part();
    } else {
        send_sak((step / 2 < s_levels) ? 0x04 : 0x08);
    }
}

static int select_card(int levels, uint8_t *uid, iso14a_card_select_t *card) {
    s_answers = 0;
    s_levels = levels;
    fw_card = card_with_levels;
    iso14443a_setup(FPGA_HF_ISO14443A_READER_LISTEN);
    return iso14443a_select_card(uid, card, NULL, true, 0, true);
}

static void test_select(void) {
    for (int levels = 1; levels <= 3; levels++) {
        uint8_t uid[10] = {0};
        iso14a_card_select_t card;
        FW_CHECK(select_card(levels, uid, &card) != 0);
        FW_CHECK(card.uidlen == levels * 3 + 1);
        FW_CHECK(card.sak == 0x08);
        FW_CHECK(memcmp(uid, card.uid, sizeof(uid)) == 0);
    }
}

// a card whose UID never ends
static void test_select_endless_cascade(void) {
    uint8_t uid[10] = {0};
    FW_CHECK(select_card(100, uid, NULL) == 0);

    iso14a_card_select_t card;
    FW_CHECK(select_card(100, NULL, &card) == 0);
    FW_CHECK(card.uidlen <= sizeof(card.uid));
}

static void card_fast(void) {
    int step = s_answers++;
    if (step == 0) {
        send_atqa();
    } else {
        send_sak((step < s_levels) ? 0x04 : 0x08);
    }
}

static void fast_select(int levels, int expected) {
    uint8_t *uid = malloc(10);
    memset(uid, 0x42, 10);
    s_answers = 0;
    s_levels = levels;
    fw_card = card_fast;
    iso14443a_setup(FPGA_HF_ISO14443A_READER_LISTEN);
    FW_CHECK(iso14443a_fast_select_card(uid, 2) == expected);
    free(uid);
}

static void test_fast_select_levels(void) {
    fast_select(2, 1);
}

// the card asks for more of the UID than there is
static void test_fast_select_endless_cascade(void) {
    fast_select(100, 0);
}

// Two cards that differ in bit 11 of the UID
static void two_cards(void) {
    const uint8_t uid[5] = {0x01, 0x0A, 0x04, 0x08, 0x07};
    switch (s_answers++) {
        case 0:
            send_atqa();
            break;
        case 1:
            fw_card_send_bits(uid, sizeof(uid), 0, 11);
            break;
        case 2:
            fw_card_send_bits(uid, sizeof(uid), 12, FW_NO_COLLISION);
            break;
        default:
            send_sak(0x08);
    }
}

static void test_select_collision(void) {
    uint8_t uid[10] = {0};
    s_answers = 0;
    fw_card = two_cards;
    iso14443a_setup(FPGA_HF_ISO14443A_READER_LISTEN);
    FW_CHECK(iso14443a_select_card(uid, NULL, NULL, true, 0, true) != 0);
    FW_CHECK(memcmp(uid, "\x01\x0A\x04\x08", 4) == 0);
}

// a UID has 40 bits with its checksum, these answers are longer
static size_t s_late_bit = 0;
static void two_long_cards(void) {
    const uint8_t frame[60] = {0x01, 0x0A, 0x04, 0x08, 0x07};
    int step = s_answers++;
    if (step == 0) {
        send_atqa();
    } else if (step == 1) {
        fw_card_send_bits(frame, sizeof(frame), 0, s_late_bit);
    } else if (step == 2) {
        fw_card_send(frame, sizeof(frame));
    }
}

static void late_collision(size_t bit) {
    uint8_t uid[10] = {0};
    s_answers = 0;
    s_late_bit = bit;
    fw_card = two_long_cards;
    iso14443a_setup(FPGA_HF_ISO14443A_READER_LISTEN);
    FW_CHECK(iso14443a_select_card(uid, NULL, NULL, true, 0, true) == 0);
}

static void test_select_late_collision(void) {
    late_collision(100);
}

static void test_select_long_answer(void) {
    late_collision(11);
}

// Tag simulation

static const uint8_t *s_command = NULL;
static size_t s_command_len = 0;

static void reader_one_command(void) {
    if (s_command == NULL) {
        fw_stop = true;
        return;
    }
    fw_reader_send(s_command, s_command_len);
    s_command = NULL;
}

static void simulate(uint8_t tag_type, const uint8_t *command, size_t len) {
    uint8_t uid[10] = {0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
    s_command = command;
    s_command_len = len;
    fw_reader = reader_one_command;
    BigBuf_get_EM_addr();
    SimulateIso14443aTag(tag_type, FLAG_7B_UID_IN_DATA, uid, 0);
}

static void test_sim_fast_read(void) {
    const uint8_t command[5] = {MIFARE_ULEV1_FASTREAD, 0x04, 0x0F};
    simulate(7, command, sizeof(command));
    // 12 pages and the checksum
    FW_CHECK(BigBuf_get_traceLen() > 50);
}

// more pages than one frame can hold
static void test_sim_fast_read_all(void) {
    const uint8_t command[5] = {MIFARE_ULEV1_FASTREAD, 0x00, 0xFF};
    simulate(7, command, sizeof(command));
}

// the last page lies before the first
static void test_sim_fast_read_backwards(void) {
    const uint8_t command[5] = {MIFARE_ULEV1_FASTREAD, 0x04, 0x00};
    simulate(7, command, sizeof(command));
}

// hf 14a raw

static void raw(uint32_t flags, size_t data_len, uint16_t lenbits) {
    static PacketCommandNG packet;
    iso14a_raw_cmd_t *cmd = (iso14a_raw_cmd_t *)packet.data.asBytes;
    packet.ng = true;
    packet.length = sizeof(iso14a_raw_cmd_t) + data_len;
    cmd->flags = flags;
    cmd->len = (flags & ISO14A_USE_CUSTOM_POLLING) ? 0 : data_len;
    cmd->lenbits = lenbits;
    if (flags & ISO14A_USE_CUSTOM_POLLING) {
        iso14a_polling_parameters_t *polling = (iso14a_polling_parameters_t *)cmd->data;
        *polling = WUPA_POLLING_PARAMETERS;
        polling->frame_count = s_command_len;
        polling->frames[0].frame_length = lenbits;
        polling->frames[0].last_byte_bits = 8;
        polling->frames[1] = polling->frames[0];
    }
    ReaderIso14443a(&packet);
}

static void test_raw(void) {
    raw(ISO14A_CONNECT | ISO14A_NO_SELECT | ISO14A_RAW | ISO14A_APPEND_CRC, 60, 0);
    FW_CHECK(fw_reply_status == PM3_SUCCESS);
    FW_CHECK(BigBuf_get_traceLen() > 62);
    // REQA, only the number of bits is set
    raw(ISO14A_CONNECT | ISO14A_NO_SELECT | ISO14A_RAW, 0, 7);
    FW_CHECK(fw_reply_status == PM3_SUCCESS);
}

static void test_client_raw_long(void) {
    raw(ISO14A_CONNECT | ISO14A_NO_SELECT | ISO14A_RAW, 500, 0);
    FW_CHECK(fw_reply_status == PM3_EINVARG);
}

static void test_client_raw_many_bits(void) {
    raw(ISO14A_CONNECT | ISO14A_NO_SELECT | ISO14A_RAW | ISO14A_NO_PARITY, 10, 0xFFFF);
    FW_CHECK(fw_reply_status == PM3_EINVARG);
}

static void test_polling(void) {
    s_command_len = 2;
    raw(ISO14A_CONNECT | ISO14A_USE_CUSTOM_POLLING, sizeof(iso14a_polling_parameters_t), 1);
    FW_CHECK(fw_reply_status == PM3_SUCCESS);
}

static void test_client_polling_long(void) {
    s_command_len = 2;
    raw(ISO14A_CONNECT | ISO14A_USE_CUSTOM_POLLING, sizeof(iso14a_polling_parameters_t), 0xFF);
    FW_CHECK(fw_reply_status == PM3_EINVARG);
}

const fw_test_t fw_tests[] = {
    {"select", test_select},
    {"select_endless_cascade", test_select_endless_cascade},
    {"select_collision", test_select_collision},
    {"select_late_collision", test_select_late_collision},
    {"select_long_answer", test_select_long_answer},
    {"fast_select", test_fast_select_levels},
    {"fast_select_endless_cascade", test_fast_select_endless_cascade},
    {"sim_fast_read", test_sim_fast_read},
    {"sim_fast_read_all", test_sim_fast_read_all},
    {"sim_fast_read_backwards", test_sim_fast_read_backwards},
    {"raw", test_raw},
    {"client_raw_long", test_client_raw_long},
    {"client_raw_many_bits", test_client_raw_many_bits},
    {"polling", test_polling},
    {"client_polling_long", test_client_polling_long},
    {NULL, NULL}
};
