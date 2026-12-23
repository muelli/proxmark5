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
// LF sampling
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "../../armsrc/lfsampling.c"

static void cotag(uint8_t first_low) {
    fw_sample(200);
    fw_sample(first_low);
    fw_sample(200);
    doCotagAcquisition();
}

static void test_cotag(void) {
    cotag(50);
}

// the first sample that counts is neither high nor low
static void test_cotag_undecided(void) {
    cotag(COTAG_ZERO_THRESHOLD);
}

const fw_test_t fw_tests[] = {
    {"cotag", test_cotag},
    {"cotag_undecided", test_cotag_undecided},
    {NULL, NULL}
};
