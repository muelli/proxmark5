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
// BogitoRun, with a reader that authenticates many times
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "proxmark3_arm.h"
#include "util.h"

static uint8_t *s_buffer = NULL;
static size_t s_size = 0;

bool FpgaSetupSscRxDmaRepeat(void *buf, uint16_t len) {
    s_buffer = buf;
    s_size = len;
    return true;
}

// The next sample, the reader in the high half. Two make up one of the decoder.
static uint16_t next_sample(void) {
    static size_t pos = 0;
    static uint8_t sample = 0;
    if (pos % 2 == 0) {
        sample = fw_rx_sample();
        s_buffer[pos % s_size] = sample & 0xF0;
    } else {
        s_buffer[pos % s_size] = sample << 4;
    }
    pos++;
    return s_size - (pos % s_size);
}
#define FPGA_SSC_DMA_RX_Remaining_Count next_sample
#undef BUTTON_PRESS
#define BUTTON_PRESS() fw_stop

void StandAloneMode(void) {}

#include "../../armsrc/Standalone/hf_bog.c"

static int s_auths = 0;
static uint32_t s_stored = 0;

int rdv40_spiffs_write(const char *filename, const uint8_t *src, uint32_t size, RDV40SpiFFSSafetyLevel level) {
    s_stored = size;
    Dbhexdump(size, src, false);
    return 0;
}

static void reader(void) {
    const uint8_t auth[] = {MIFARE_ULEV1_AUTH, 0x01, 0x02, 0x03, 0x04, 0x00, 0x00};
    if (s_auths-- > 0) {
        fw_reader_send(auth, sizeof(auth));
    } else {
        fw_stop = true;
    }
}

static void test_sniff(void) {
    s_auths = 3;
    fw_reader = reader;
    RunMod();
    FW_CHECK(s_stored == 3 * 4);
}

static void test_reader_many_auths(void) {
    s_auths = MAX_PWDS_PER_SESSION + 10;
    fw_reader = reader;
    RunMod();
    FW_CHECK(s_stored == MAX_PWDS_PER_SESSION * 4);
}

const fw_test_t fw_tests[] = {
    {"sniff", test_sniff},
    {"reader_many_auths", test_reader_many_auths},
    {NULL, NULL}
};
