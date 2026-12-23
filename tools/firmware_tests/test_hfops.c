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
// TEXKOM simulation as the first command that needs the FPGA image
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "../../armsrc/hfops.c"

static void test_texkom_first(void) {
    const uint8_t uid[8] = {0xFF, 0xFF, 0x63, 0x8C, 0x7D, 0xC4, 0x55, 0x05};
    fw_stop = true;
    HfSimulateTkm(uid, 0, 1);
    FW_CHECK(fw_memory_lost == false);
}

const fw_test_t fw_tests[] = {
    {"texkom_first", test_texkom_first},
    {NULL, NULL}
};
