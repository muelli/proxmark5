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
// USB control requests of the PM5, their lengths and endpoints are up to the host
//-----------------------------------------------------------------------------

#include "fw_test.h"
#define AT32F435RGT7
#include "../../armlib/at32_usb/usbd_class/cdc/cdc_class.c"
#include "../../armlib/at32_usb/usb_drivers/src/usbd_sdr.c"

static bool s_refused = false;
static uint16_t s_sent = 0;

void usbd_ctrl_unsupport(usbd_core_type *udev) {
    s_refused = true;
}

void usbd_ctrl_send(usbd_core_type *udev, uint8_t *buffer, uint16_t len) {
    volatile uint8_t sum = 0;
    for (uint16_t i = 0; i < len; i++) {
        sum += buffer[i];
    }
    s_sent = len;
}

void usbd_ctrl_recv(usbd_core_type *udev, uint8_t *buffer, uint16_t len) {
    memset(buffer, 0, len);
}

static void setup(uint8_t type, uint8_t request, uint16_t index, uint16_t len) {
    static usbd_core_type dev;
    dev.class_handler = &cdc_class_handler;
    dev.conn_state = USB_CONN_STATE_CONFIGURED;
    dev.setup.bmRequestType = type;
    dev.setup.bRequest = request;
    dev.setup.wIndex = index;
    dev.setup.wLength = len;
    if ((type & 0x1F) == USB_REQ_RECIPIENT_ENDPOINT) {
        usbd_endpoint_request(&dev);
    } else {
        usbd_interface_request(&dev);
    }
}

static void test_line_coding(void) {
    setup(0x21, SET_LINE_CODING, 0, 7);
    FW_CHECK(s_refused == false);
    setup(0xA1, GET_LINE_CODING, 0, 7);
    FW_CHECK(s_sent == 7);
}

static void test_set_line_coding_long(void) {
    setup(0x21, SET_LINE_CODING, 0, 0xFFFF);
    FW_CHECK(s_refused);
}

static void test_get_line_coding_long(void) {
    setup(0xA1, GET_LINE_CODING, 0, 0xFFFF);
    FW_CHECK(s_sent == 8);
}

static void test_endpoint_status(void) {
    setup(0x82, USB_STD_REQ_GET_STATUS, 0x81, 2);
    FW_CHECK(s_sent == 2);
    setup(0x82, USB_STD_REQ_GET_STATUS, 0xFF, 2);
    FW_CHECK(s_refused);
}

const fw_test_t fw_tests[] = {
    {"line_coding", test_line_coding},
    {"set_line_coding_long", test_set_line_coding_long},
    {"get_line_coding_long", test_get_line_coding_long},
    {"endpoint_status", test_endpoint_status},
    {NULL, NULL}
};
