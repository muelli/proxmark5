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
// UNISNIFF, with a config file that fills its buffer and an unknown protocol
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "BigBuf.h"
#include "iso14443a.h"

void StandAloneMode(void) {}

static int s_sniffed = 0;
#define SniffIso14443a(param) s_sniffed++

#include "../../armsrc/Standalone/hf_unisniff.c"

static void config(const char *text) {
    fw_file = text;
    fw_file_len = strlen(text);
    BigBuf_get_EM_addr()[0] = 0;
    RunMod();
    FW_CHECK(s_sniffed == 1);
}

static void test_config(void) {
    config("protocol = 14a\nsave = none\n");
}

static void test_file_long_config(void) {
    static char text[200];
    memset(text, 'a', sizeof(text) - 1);
    config(text);
}

static void test_client_unknown_protocol(void) {
    g_dbglevel = DBG_DEBUG;
    strcpy((char *)BigBuf_get_EM_addr(), "xyz");
    fw_stop = true;
    RunMod();
}

const fw_test_t fw_tests[] = {
    {"config", test_config},
    {"file_long_config", test_file_long_config},
    {"client_unknown_protocol", test_client_unknown_protocol},
    {NULL, NULL}
};
