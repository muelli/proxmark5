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
// LF tags read by the device itself
//-----------------------------------------------------------------------------

#include "fw_test.h"

// a demodulated AWID tag, the format length is up to the tag
static uint8_t s_format = 0;
static int fake_awid(uint8_t *dest, size_t *size, int *wave_start) {
    const int start = 10;
    memset(dest, 0, 200);
    for (int i = 0; i < 8; i++) {
        // three data bits, then their odd parity
        dest[start + 8 + i + i / 3] = (s_format >> (7 - i)) & 1;
    }
    for (int i = 0; i < 22; i++) {
        uint8_t *group = dest + start + 8 + i * 4;
        group[3] = group[0] ^ group[1] ^ group[2] ^ 1;
    }
    *size = 96;
    return start;
}
#define detectAWID fake_awid
#include "../../armsrc/lfops.c"

static void watch_awid(uint8_t format) {
    uint32_t high = 0, low = 0;
    s_format = format;
    FW_CHECK(lf_awid_watch(1, &high, &low, false) == PM3_SUCCESS);
}

static void test_awid(void) {
    watch_awid(26);
    watch_awid(37);
}

static void test_awid_short_format(void) {
    watch_awid(0);
}

const fw_test_t fw_tests[] = {
    {"awid", test_awid},
    {"awid_short_format", test_awid_short_format},
    {NULL, NULL}
};
