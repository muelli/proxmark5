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
// EM4x50 standalone mode, with a file of too many words
//-----------------------------------------------------------------------------

#include "fw_test.h"

void StandAloneMode(void) {}

#include "../../armsrc/Standalone/lf_tharexde.c"

static bool load(int words) {
    static char text[1000];
    uint32_t tag[EM4X50_NO_WORDS] = {0};
    for (int i = 0; i < words; i++) {
        sprintf(text + 9 * i, "%08X\n", i);
    }
    fw_file = text;
    fw_file_len = 9 * words;
    bool ok = get_input_data_from_file(tag, LF_EM4X50_INPUTFILE_SIM);
    FW_CHECK(tag[2] == 2);
    return ok;
}

static void test_words(void) {
    FW_CHECK(load(EM4X50_NO_WORDS));
}

static void test_file_many_words(void) {
    FW_CHECK(load(100) == false);
}

const fw_test_t fw_tests[] = {
    {"words", test_words},
    {"file_many_words", test_file_many_words},
    {NULL, NULL}
};
