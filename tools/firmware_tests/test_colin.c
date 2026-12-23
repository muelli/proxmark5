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
// VIGIKPWN, with key schemas in flash memory that are not as expected
//-----------------------------------------------------------------------------

#include "fw_test.h"
#include "vtsend.h"

void StandAloneMode(void) {}
int vtsend_cursor_position(vtsend_t *p, const int column, const int line) { return 0; }

#include "../../armsrc/Standalone/hf_colin.c"

#define KEY "\"0x8829da9daf76\""

static void load(const char *json) {
    fw_file = json;
    fw_file_len = strlen(json);
    add_schemas_from_json_in_spiffs("schemas");
}

static void test_schema(void) {
    load("[{\"name\":\"a\",\"trigger\":" KEY ",\"keysA\":[" KEY "," KEY "],\"keysB\":[" KEY "]}]");
    FW_CHECK(colin_total_schemas == 1);
    FW_CHECK(strcmp((char *)colin_Schemas[0].name, "a") == 0);
    FW_CHECK(colin_Schemas[0].trigger == 0x8829da9daf76);
    FW_CHECK(colin_Schemas[0].keysA[1] == 0x8829da9daf76);
}

static void test_file_no_name(void) {
    load("[{\"keysA\":[" KEY "],\"keysB\":[" KEY "]}]");
    FW_CHECK(colin_total_schemas == 0);
}

static void test_file_long_key(void) {
    load("[{\"name\":\"a\",\"trigger\":" KEY ",\"keysA\":[\"0x00000000000000000000000000000000008829da9daf76\"]}]");
}

static void test_file_many_keys(void) {
    char json[1000] = "[{\"name\":\"a\",\"trigger\":" KEY ",\"keysB\":[" KEY;
    for (int i = 0; i < 20; i++) {
        strcat(json, "," KEY);
    }
    strcat(json, "]}]");
    load(json);
    FW_CHECK(colin_total_schemas == 1);
}

const fw_test_t fw_tests[] = {
    {"schema", test_schema},
    {"file_no_name", test_file_no_name},
    {"file_long_key", test_file_long_key},
    {"file_many_keys", test_file_many_keys},
    {NULL, NULL}
};
