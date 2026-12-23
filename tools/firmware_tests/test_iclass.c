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
// iCLASS simulation and reading, with a chip that has more memory than the
// emulator, and a tag that sends more than was asked for
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "iso15693.h"

static int reader_frame(uint8_t *received, size_t received_max_len, uint32_t *eof_time, bool allow_usb_interrupt);
static int tag_frame(uint8_t *response, uint16_t max_len, uint16_t timeout, uint32_t *eof_time, bool fsk, bool recv_speed, uint16_t *resp_len);
#define GetIso15693CommandFromReader reader_frame
#define GetIso15693AnswerFromTag tag_frame
#include "../../armsrc/iclass.c"

static int s_step = 0;
static uint8_t s_page = 0;
static bool s_check = false;
static size_t s_answer_len = 10;

static int reader_frame(uint8_t *received, size_t received_max_len, uint32_t *eof_time, bool allow_usb_interrupt) {
    switch (s_step++) {
        case 0:
            received[0] = ICLASS_CMD_ACTALL;
            return 1;
        case 1:
            received[0] = ICLASS_CMD_READ_OR_IDENTIFY;
            return 1;
        case 2:
            // the CSN is all zeros
            memset(received, 0, 9);
            received[0] = 0x80 | ICLASS_CMD_SELECT;
            return 9;
        case 3:
            if (s_check) {
                // the reader authenticates, the simulation goes on with the next CSN
                memset(received, 0x22, 9);
                received[0] = ICLASS_CMD_CHECK;
                s_step = 0;
                return 9;
            }
            received[0] = 0x80 | ICLASS_CMD_PAGESEL;
            received[1] = s_page;
            AddCrc(received + 1, 1);
            return 4;
        default:
            // the button
            return -1;
    }
}

static int tag_frame(uint8_t *response, uint16_t max_len, uint16_t timeout, uint32_t *eof_time, bool fsk, bool recv_speed, uint16_t *resp_len) {
    // ACTALL, IDENTIFY, SELECT, the page, configuration, issuer area, and e-purse without a CRC
    s_step++;
    size_t len = (s_step == 4) ? s_answer_len : (s_step == 7) ? 8 : 10;
    *resp_len = MIN(len, max_len);
    memset(response, 0x11, *resp_len);
    return PM3_SUCCESS;
}

static void simulate(uint8_t config, uint8_t page) {
    uint8_t *em = BigBuf_get_EM_addr();
    memset(em, 0, CARD_MEMORY_SIZE);
    em[8 + 5] = config;
    s_page = page;
    iclass_simulate(ICLASS_SIM_MODE_FULL, 0, false, true, NULL, NULL, NULL);
    FW_CHECK(s_step > 4);
}

static void test_sim_16k(void) {
    simulate(0x1F, 7);
}

// 8 pages of 2048 bytes
static void test_sim_large_pages(void) {
    simulate(0x9F, 7);
}

static void test_select_page(void) {
    picopass_hdr_t hdr;
    uint32_t eof_time = 0;
    FW_CHECK(select_iclass_tag_and_page(&hdr, false, &eof_time, false, 1));
}

static void test_select_page_long_answer(void) {
    picopass_hdr_t hdr;
    uint32_t eof_time = 0;
    s_answer_len = 30;
    select_iclass_tag_and_page(&hdr, false, &eof_time, false, 1);
}

static void keyroll(uint8_t num_csns) {
    uint8_t csns[PM3_CMD_DATA_SIZE] = {0};
    s_check = true;
    iclass_simulate(ICLASS_SIM_MODE_READER_ATTACK_KEYROLL, num_csns, true, true, csns, NULL, NULL);
}

static void test_keyroll(void) {
    keyroll(9);
    FW_CHECK(fw_reply_len == sizeof(iclass_sim_resp_t) + 9 * 32);
}

static void test_client_many_csns(void) {
    // the first MAC for the second key is right behind the buffer
    keyroll(PM3_CMD_DATA_SIZE / EPURSE_MAC_SIZE);
}

const fw_test_t fw_tests[] = {
    {"sim_16k", test_sim_16k},
    {"sim_large_pages", test_sim_large_pages},
    {"select_page", test_select_page},
    {"select_page_long_answer", test_select_page_long_answer},
    {"keyroll", test_keyroll},
    {"client_many_csns", test_client_many_csns},
    {NULL, NULL}
};
