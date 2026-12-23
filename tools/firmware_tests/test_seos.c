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
// SEOS simulation, with a reader that selects an application
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "../../armsrc/seos.c"

static int s_step = 0;

static seos_emulate_req_t s_request = {
    .uid = {0x01, 0x02, 0x03, 0x04},
    .uid_len = 4,
    .hash_alg = SEOS_HASHING_SHA256,
    .diversifier_len = 7,
    .oid = {0x11, 0x22},
    .oid_len = 2,
};

static void send_crc(const uint8_t *data, size_t len) {
    uint8_t frame[64];
    memcpy(frame, data, len);
    AddCrc14A(frame, len);
    fw_reader_send(frame, len + CRC16_SIZE);
}

static void reader(void) {
    const uint8_t select[] = {0x93, 0x70, 0x01, 0x02, 0x03, 0x04, 0x04};
    const uint8_t rats[] = {ISO14443A_CMD_RATS, 0x80};
    uint8_t select_oid[60] = {0x02, 0x80, 0xA5, 0x04, 0x00, 2 + s_request.oid_len, 0x06, s_request.oid_len, 0x11, 0x22};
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
            send_crc(rats, sizeof(rats));
            break;
        case 3:
            send_crc(select_oid, 9 + s_request.oid_len);
            break;
        default:
            fw_stop = true;
    }
}

static void select_oid(uint8_t algorithm) {
    s_request.encr_alg = algorithm;
    fw_reader = reader;
    SimulateSeos(&s_request);
    FW_CHECK(fw_memory_lost == false);
    FW_CHECK(s_step > 4);
    // cryptogram, CMAC, and status
    FW_CHECK(BigBuf_get_traceLen() > 100);
}

static void test_select_oid_aes(void) {
    select_oid(SEOS_ENCRYPTION_AES);
}

static void test_select_oid_3des(void) {
    select_oid(SEOS_ENCRYPTION_2K3DES);
}

static void test_client_long_oid(void) {
    s_request.oid_len = 40;
    s_request.encr_alg = SEOS_ENCRYPTION_AES;
    fw_reader = reader;
    SimulateSeos(&s_request);
    FW_CHECK(fw_reply_status == PM3_EINVARG);
}

const fw_test_t fw_tests[] = {
    {"select_oid_3des", test_select_oid_3des},
    {"select_oid_aes", test_select_oid_aes},
    {"client_long_oid", test_client_long_oid},
    {NULL, NULL}
};
