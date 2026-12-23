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
// DESFire simulation, with card images whose offsets leave the image
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "../../armsrc/desfiresim.c"

// the PICC, one application, and one file of 32 bytes
static desfire_em_hdr_t *image(void) {
    uint8_t *em = BigBuf_get_EM_addr();
    memset(em, 0, CARD_MEMORY_SIZE);
    desfire_em_hdr_t *hdr = (desfire_em_hdr_t *)em;
    hdr->magic = DESFIRE_EM_MAGIC;
    hdr->layout = DESFIRE_EM_LAYOUT_VERSION;
    hdr->appcount = 2;
    hdr->filecount = 1;
    hdr->app_off = sizeof(desfire_em_hdr_t);
    hdr->file_off = hdr->app_off + 2 * sizeof(desfire_em_app_t);
    hdr->key_off = hdr->file_off + sizeof(desfire_em_file_t);
    hdr->tables_end = hdr->key_off;
    hdr->size = BigBuf_get_EM_size();
    hdr->data_start = hdr->size - 32;
    ((desfire_em_app_t *)(em + hdr->app_off))[1].aid[0] = 0x11;
    desfire_em_file_t *file = (desfire_em_file_t *)(em + hdr->file_off);
    file->app = 1;
    file->dataoff = hdr->data_start;
    file->datalen = 32;
    file->u.data.size = 32;
    return hdr;
}

// reads the file as the reader does, returns the length of the answer
static size_t read_file(void) {
    static desfire_sim_state_t st;
    uint8_t out[256];
    if (desfire_sim_load(&st) == false) {
        return 0;
    }
    st.selected = desfire_sim_find_app(&st, 0x11);
    const desfire_em_file_t *file = (st.selected < 0) ? NULL : desfire_sim_find_file(&st, 0);
    return (file == NULL) ? 0 : desfire_sim_read_start(&st, file, 0, 0, 1, file->u.data.size, DESFIRE_SIM_COMM_PLAIN, out);
}

static void test_read(void) {
    image();
    FW_CHECK(read_file() == 1 + 32);
}

static void test_image_apps_outside(void) {
    image()->app_off = 0xFFF0;
    FW_CHECK(read_file() == 0);
}

static void test_image_file_outside(void) {
    desfire_em_hdr_t *hdr = image();
    ((desfire_em_file_t *)((uint8_t *)hdr + hdr->file_off))->dataoff = 0xFFF0;
    FW_CHECK(read_file() == 0);
}

const fw_test_t fw_tests[] = {
    {"read", test_read},
    {"image_apps_outside", test_image_apps_outside},
    {"image_file_outside", test_image_file_outside},
    {NULL, NULL}
};
