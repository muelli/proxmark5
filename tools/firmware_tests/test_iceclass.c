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
// iceCLASS, with a dump file larger than the emulator memory
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "iclass.h"

void StandAloneMode(void) {}
#define iclass_simulate(...)

#include "../../armsrc/Standalone/hf_iceclass.c"

static uint8_t s_dump[4 * CARD_MEMORY_SIZE] = {0x12};

static void full_simulation(size_t len) {
    fw_file = s_dump;
    fw_file_len = len;
    fullsim_mode();
    FW_CHECK(BigBuf_get_EM_addr()[0] == 0x12);
}

static void test_dump(void) {
    full_simulation(2048);
}

static void test_file_long_dump(void) {
    full_simulation(sizeof(s_dump));
}

const fw_test_t fw_tests[] = {
    {"dump", test_dump},
    {"file_long_dump", test_file_long_dump},
    {NULL, NULL}
};
