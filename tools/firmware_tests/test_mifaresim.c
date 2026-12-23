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
// MIFARE Classic simulation, with a reader that authenticates
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "../../armsrc/mifaresim.c"

#define VALUE_BLOCK 5

static const uint8_t s_uid[4] = {0x01, 0x02, 0x03, 0x04};
static int s_step = 0;
static int s_reads = 0;
static uint8_t s_cmd = 0;
static struct Crypto1State s_reader = {0, 0};

static void send_plain(const uint8_t *data, size_t len) {
    uint8_t frame[20];
    memcpy(frame, data, len);
    AddCrc14A(frame, len);
    fw_reader_send(frame, len + CRC16_SIZE);
}

static void send_encrypted(const uint8_t *data, size_t len) {
    uint8_t frame[20], par[MAX_MIFARE_PARITY_SIZE];
    memcpy(frame, data, len);
    AddCrc14A(frame, len);
    mf_crypto1_encrypt(&s_reader, frame, len + CRC16_SIZE, par);
    fw_reader_send(frame, len + CRC16_SIZE);
}

// the answer of the tag moves the cipher on
static void receive_encrypted(int bits) {
    for (int i = 0; i < bits; i++) {
        crypto1_bit(&s_reader, 0, 0);
    }
}

// 0 until there is one
static uint32_t last_answer(void) {
    const uint8_t *trace = BigBuf_get_addr();
    uint32_t pos = 0, answer = 0;
    while (pos < BigBuf_get_traceLen()) {
        const tracelog_hdr_t *hdr = (const tracelog_hdr_t *)(trace + pos);
        if (hdr->isResponse && hdr->data_len == 4) {
            answer = bytes_to_num(hdr->frame, 4);
        }
        pos += TRACELOG_HDR_LEN + hdr->data_len + TRACELOG_PARITY_LEN(hdr);
    }
    return answer;
}

static void answer_nonce(uint32_t nt) {
    const uint32_t uid = bytes_to_num(s_uid, 4);
    uint8_t frame[8] = {0};
    crypto1_init(&s_reader, 0xFFFFFFFFFFFF);
    crypto1_word(&s_reader, uid ^ nt, 0);
    // the reader nonce is 0
    for (int i = 0; i < 4; i++) {
        frame[i] = crypto1_byte(&s_reader, 0, 0);
    }
    num_to_bytes(prng_successor(nt, 64) ^ crypto1_word(&s_reader, 0, 0), 4, frame + 4);
    fw_reader_send(frame, sizeof(frame));
}

static void reader(void) {
    const uint8_t select[] = {0x93, 0x70, 0x01, 0x02, 0x03, 0x04, 0x04};
    const uint8_t auth[] = {MIFARE_AUTH_KEYA, VALUE_BLOCK};
    switch (s_step++) {
        case 0: {
            uint8_t wupa = ISO14443A_CMD_WUPA;
            fw_reader_send(&wupa, 1);
            break;
        }
        case 1:
            send_plain(select, sizeof(select));
            break;
        case 2:
            send_plain(auth, sizeof(auth));
            break;
        case 3:
            // the firmware logs its answer after it sent it
            if (last_answer() == 0) {
                s_step--;
            } else {
                answer_nonce(last_answer());
            }
            break;
        case 4: {
            const uint8_t cmd[] = {s_cmd, (s_cmd == ISO14443A_CMD_READBLOCK) ? 4 : VALUE_BLOCK};
            receive_encrypted(32);
            send_encrypted(cmd, sizeof(cmd));
            break;
        }
        case 5: {
            if (s_cmd == ISO14443A_CMD_READBLOCK) {
                if (--s_reads > 0) {
                    const uint8_t cmd[] = {ISO14443A_CMD_READBLOCK, 4};
                    receive_encrypted(18 * 8);
                    send_encrypted(cmd, sizeof(cmd));
                    s_step--;
                } else {
                    fw_stop = true;
                }
                break;
            }
            const uint8_t operand[] = {0x01, 0x00, 0x00, 0x00};
            receive_encrypted(4);
            send_encrypted(operand, sizeof(operand));
            break;
        }
        case 6: {
            const uint8_t transfer[] = {MIFARE_CMD_TRANSFER, VALUE_BLOCK};
            send_encrypted(transfer, sizeof(transfer));
            break;
        }
        default:
            fw_stop = true;
    }
}

static uint8_t *simulate(uint8_t cmd, uint16_t flags) {
    uint8_t *em = BigBuf_get_EM_addr();
    uint8_t uid[10] = {0};
    const uint8_t trailer[16] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x07, 0x80, 0x69, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    memset(em, 0, 1024);
    memcpy(em, s_uid, 4);
    em[4] = 0x04;
    for (int i = 0; i < 16; i++) {
        memcpy(em + (i * 4 + 3) * MIFARE_BLOCK_SIZE, trailer, sizeof(trailer));
    }
    emlSetValBl(100, VALUE_BLOCK, VALUE_BLOCK);
    memcpy(uid, s_uid, 4);
    // the nonce comes from the clock
    fw_ticks = 0x12345678;
    s_cmd = cmd;
    fw_reader = reader;
    Mifare1ksim(flags | FLAG_MF_1K | FLAG_4B_UID_IN_DATA, 0, uid, 0, 0);
    return BigBuf_get_EM_addr();
}

static void value(uint8_t cmd, uint32_t expected) {
    simulate(cmd, 0);
    uint32_t result = 0;
    uint8_t block = 0;
    FW_CHECK(s_step > 6);
    FW_CHECK(emlGetValBl(&result, &block, VALUE_BLOCK) == PM3_SUCCESS);
    FW_CHECK(result == expected);
}

static void test_increment(void) {
    value(MIFARE_CMD_INC, 101);
}

static void test_decrement(void) {
    value(MIFARE_CMD_DEC, 99);
}

static void test_restore(void) {
    value(MIFARE_CMD_RESTORE, 100);
}

static void test_read(void) {
    s_reads = 5;
    simulate(ISO14443A_CMD_READBLOCK, 0);
    FW_CHECK(s_reads == 0);
}

// the length byte of block 4 changes with the second read
static void test_cve_many_reads(void) {
    s_reads = 200;
    const uint8_t *em = simulate(ISO14443A_CMD_READBLOCK, FLAG_CVE21_0430);
    FW_CHECK(s_reads == 0);
    FW_CHECK(memcmp(em, s_uid, 4) == 0);
    FW_CHECK(em[4 * MIFARE_BLOCK_SIZE + 1] == 0xFE);
}

const fw_test_t fw_tests[] = {
    {"read", test_read},
    {"increment", test_increment},
    {"decrement", test_decrement},
    {"restore", test_restore},
    {"cve_many_reads", test_cve_many_reads},
    {NULL, NULL}
};
