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
// ISO15693, with a tag that does not answer, and the answers of the simulator
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "../../armsrc/iso15693.c"

static void test_tag_answer(void) {
    uint8_t answer[34] = {0};
    CodeIso15693AsTag(answer, sizeof(answer));
    FW_CHECK(get_tosend()->max == 2 * sizeof(answer) + 2);
}

// READ MULTIPLE BLOCKS of a tag with 64 blocks of 32 bytes
static void test_tag_long_answer(void) {
    uint8_t answer[ISO15693_MAX_RESPONSE_LENGTH] = {0};
    CodeIso15693AsTag(answer, sizeof(answer) - 1);
    FW_CHECK(get_tosend()->max <= TOSEND_BUFFER_SIZE);
}

static void test_reader_no_tag(void) {
    ReaderIso15693(NULL);
    FW_CHECK(fw_reply_cmd == CMD_HF_ISO15693_READER);
    FW_CHECK(fw_reply_status == PM3_EFAILED);
}

const fw_test_t fw_tests[] = {
    {"tag_answer", test_tag_answer},
    {"tag_long_answer", test_tag_long_answer},
    {"reader_no_tag", test_reader_no_tag},
    {NULL, NULL}
};
