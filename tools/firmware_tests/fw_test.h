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
// Runs functions of the firmware on the host, with a card or a reader that the
// test plays. The address sanitizer finds what leaves a buffer.
//-----------------------------------------------------------------------------

#ifndef FW_TEST_H__
#define FW_TEST_H__

#include <string.h>
#include "common.h"

// the string.h of the firmware lacks this one
char *strstr(const char *haystack, const char *needle);

typedef struct {
    const char *name;
    void (*run)(void);
} fw_test_t;

// supplied by each test file, ends with an empty entry
extern const fw_test_t fw_tests[];

#define FW_CHECK(cond) fw_check((cond), #cond, __FILE__, __LINE__)
void fw_check(bool ok, const char *cond, const char *file, int line);

// queues one sample of the FPGA
void fw_sample(uint8_t sample);

// ISO14443-A answers of a card. Called after the firmware sent a frame, queues
// the answer with fw_card_send() or stays silent.
extern void (*fw_card)(void);
void fw_card_send(const uint8_t *frame, size_t len);
// the same from bit `first` on, with a second card that differs in bit `collision`
void fw_card_send_bits(const uint8_t *frame, size_t len, size_t first, size_t collision);
#define FW_NO_COLLISION 0xFFFFFF

// ISO14443-A frames of a reader, for the tag simulators. Called when the
// firmware listens and nothing is queued. Queues the next frame with
// fw_reader_send() or ends the simulation with fw_stop.
extern void (*fw_reader)(void);
void fw_reader_send(const uint8_t *frame, size_t len);

// A falling edge in the field of an LF reader, `ticks` after the last one. The
// frame ends when no more edges are queued.
void fw_reader_gap(uint16_t ticks);
// a frame of a Hitag reader, MSB first
void fw_hitag_send(const uint8_t *frame, size_t bits);

// true while the LF field is off, looked at by the firmware to count the carrier
extern bool (*fw_clock)(void);

// data_available() returns this: ends whatever waits for the client
extern bool fw_stop;

// the one file in flash memory. What a test sees written is only read.
extern const void *fw_file;
extern size_t fw_file_len;

// time, moves on with every look at a clock
extern uint32_t fw_ticks;

// set when the first FPGA image is loaded while something is allocated from
// BigBuf: loading frees and clears all but the emulator memory
extern bool fw_memory_lost;

// the first messages of the firmware
extern char fw_messages[];

// the last reply to the client
extern uint16_t fw_reply_cmd;
extern int fw_reply_status;
extern uint8_t fw_reply_data[];
extern size_t fw_reply_len;

#endif // FW_TEST_H__
