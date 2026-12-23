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
// Debug messages, and a link of the file system that has no NUL
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "logtext.h"

// printf.c has types that clash with those of stdio.h
int snprintf(char *str, size_t size, const char *format, ...);


// the text is found by its address instead of its offset
static int fake_logtext_get(const uint8_t *blob, size_t blob_len, uint32_t off, char *out, size_t outsz) {
    snprintf(out, outsz, "%s", (const char *)(uintptr_t)off);
    return 0;
}
#define logtext_get fake_logtext_get
#define sprintf fw_sprintf
#define vsprintf fw_vsprintf
#include "../../armsrc/printf.c"
#include "../../armsrc/dbprint.c"
#include "../../armsrc/spiffs.c"

// one file, a link
s32_t SPIFFS_mount(spiffs *fs, spiffs_config *config, u8_t *work, u8_t *fd_space, u32_t fd_space_size, void *cache, u32_t cache_size, spiffs_check_callback check_cb_f) { return SPIFFS_OK; }
void SPIFFS_unmount(spiffs *fs) {}
s32_t SPIFFS_errno(spiffs *fs) { return SPIFFS_OK; }
void SPIFFS_clearerr(spiffs *fs) {}
static size_t s_path_len = 0;
spiffs_file SPIFFS_open(spiffs *fs, const char *path, spiffs_flags flags, spiffs_mode mode) {
    s_path_len = strlen(path);
    return 1;
}
s32_t SPIFFS_close(spiffs *fs, spiffs_file fh) { return SPIFFS_OK; }
s32_t SPIFFS_closedir(spiffs_DIR *d) { return SPIFFS_OK; }
spiffs_DIR *SPIFFS_opendir(spiffs *fs, const char *name, spiffs_DIR *d) { return d; }

struct spiffs_dirent *SPIFFS_readdir(spiffs_DIR *d, struct spiffs_dirent *e) {
    static bool done = false;
    if (done) {
        return NULL;
    }
    done = true;
    memset(e, 0, sizeof(*e));
    strcpy((char *)e->name, "file.lnk");
    return e;
}

s32_t SPIFFS_read(spiffs *fs, spiffs_file fh, void *buf, s32_t len) {
    memset(buf, 'A', len);
    return len;
}

static const char *message(void) {
    fw_reply_data[MIN(fw_reply_len, 1000)] = 0;
    return (const char *)fw_reply_data + sizeof(uint16_t);
}

static void test_message(void) {
    DbprintfLogtext("%s %04x %*D", "text", 0xAB, 2, "\x12\x34", " ");
    FW_CHECK(strcmp(message(), "text 00ab 12 34") == 0);
}

// a name of the client without a NUL goes on until the next one
static void test_long_message(void) {
    char name[600];
    memset(name, 'A', sizeof(name));
    name[sizeof(name) - 1] = 0;
    DbprintfLogtext("Filename %s", name);
    FW_CHECK(strlen(message()) == DEBUG_MAX_MSG_SIZE - 1);
}

static void test_tree_link(void) {
    rdv40_spiffs_safe_print_tree();
    FW_CHECK(strstr(message(), "(.lnk) --> AAAA") != NULL);
}

static void test_read_link(void) {
    uint8_t data[4];
    rdv40_spiffs_read_as_symlink("file", data, sizeof(data), RDV40_SPIFFS_SAFETY_SAFE);
    FW_CHECK(s_path_len == SPIFFS_OBJ_NAME_LEN - 1);
}

const fw_test_t fw_tests[] = {
    {"message", test_message},
    {"long_message", test_long_message},
    {"tree_link", test_tree_link},
    {"read_link", test_read_link},
    {NULL, NULL}
};
