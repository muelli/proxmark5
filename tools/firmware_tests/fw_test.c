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
// The parts of the firmware that need the device, replaced for the host
//-----------------------------------------------------------------------------

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fw_test.h"
#include "pm3_cmd.h"
#include "BigBuf.h"
#include "commonutil.h"
#include "ticks_apis.h"
#include "spiffs.h"

#define QUEUE_SIZE  (64 * 1024)

// BigBuf lies between these two, see the Makefile for the second one
uint32_t __bss_end__[FW_BIGBUF_SIZE / 4];

int g_dbglevel = DBG_NONE;
uint8_t g_trigger = 0;
bool g_hf_field_active = false;
bool g_tearoff_enabled = false;

void (*fw_card)(void) = NULL;
void (*fw_reader)(void) = NULL;
bool (*fw_clock)(void) = NULL;
bool fw_stop = false;
uint32_t fw_ticks = 0;
char fw_messages[2000] = {0};
uint16_t fw_reply_cmd = 0;
int fw_reply_status = 0;
uint8_t fw_reply_data[PM3_CMD_DATA_SIZE];
size_t fw_reply_len = 0;

static uint8_t s_queue[QUEUE_SIZE];
static size_t s_queue_len = 0;
static size_t s_queue_pos = 0;
static bool s_sent = false;

void fw_check(bool ok, const char *cond, const char *file, int line) {
    if (ok == false) {
        printf("%s:%d: failed: %s\n", file, line, cond);
        exit(1);
    }
}

void fw_sample(uint8_t sample) {
    if (s_queue_len < QUEUE_SIZE) {
        s_queue[s_queue_len++] = sample;
    }
}

static bool frame_bit(const uint8_t *frame, size_t pos) {
    uint8_t byte = frame[pos / 9];
    if (pos % 9 == 8) {
        return (__builtin_popcount(byte) & 1) == 0; // odd parity
    }
    return (byte >> (pos % 9)) & 1;
}

// Manchester with subcarrier, one byte of samples per bit
void fw_card_send_bits(const uint8_t *frame, size_t len, size_t first, size_t collision) {
    for (int i = 0; i < 4; i++) {
        fw_sample(0x00);
    }
    fw_sample(0xF0);
    for (size_t i = first / 8 * 9 + first % 8; i < len * 9; i++) {
        if (i == collision / 8 * 9 + collision % 8) {
            fw_sample(0xFF);
        } else {
            fw_sample(frame_bit(frame, i) ? 0xF0 : 0x0F);
        }
    }
    fw_sample(0x00);
    fw_sample(0x00);
}

void fw_card_send(const uint8_t *frame, size_t len) {
    fw_card_send_bits(frame, len, 0, FW_NO_COLLISION);
}

// modified Miller, one byte of samples per bit
void fw_reader_send(const uint8_t *frame, size_t len) {
    const uint8_t seq_x = 0xF3, seq_y = 0xFF, seq_z = 0x3F;

    // the send path takes a few of these
    for (int i = 0; i < 10; i++) {
        fw_sample(seq_y);
    }
    fw_sample(seq_z);
    bool last = false;
    for (size_t i = 0; i < len * 9; i++) {
        bool bit = frame_bit(frame, i);
        fw_sample(bit ? seq_x : last ? seq_y : seq_z);
        last = bit;
    }
    fw_sample(last ? seq_y : seq_z);
    fw_sample(seq_y);
    fw_sample(seq_y);
}

uint8_t fw_rx_sample(void) {
    // while a tag simulator sends it reads the delay of the FPGA, not the reader
    if (s_sent && fw_reader != NULL) {
        s_sent = false;
        return 0;
    }
    if (s_queue_pos == s_queue_len) {
        s_queue_pos = 0;
        s_queue_len = 0;
        if (s_sent && fw_card != NULL) {
            s_sent = false;
            fw_card();
        } else if (fw_reader != NULL && fw_stop == false) {
            fw_reader();
        }
    }
    if (s_queue_pos < s_queue_len) {
        return s_queue[s_queue_pos++];
    }
    return (fw_reader != NULL) ? 0xFF : 0x00;
}

void fw_tx_sample(uint8_t sample) {
    s_sent = true;
}

// clocks
uint32_t GetTicks(void) { return fw_ticks++; }
uint32_t GetTicksDelta(uint32_t start) { return GetTicks() - start; }
uint32_t GetTickCount(void) { return fw_ticks++ / 1000; }
uint32_t GetTickCountDelta(uint32_t start) { return GetTickCount() - start; }
uint32_t GetCountSspClk(void) { return fw_ticks++; }
uint32_t GetCountSspClkDelta(uint32_t start) { return GetCountSspClk() - start; }
void StartTicks(void) {}
void StopTicks(void) {}
void ResetTicks(void) {}
void StartTickCount(void) {}
void StartCountSspClk(void) {}
void ResetSspClk(void) {}
void StartCountUS(void) {}
uint32_t GetCountUS(void) { return fw_ticks++; }
void StartPrecisionCounter(void) {}
void ResetPrecisionCounter(void) {}
void StopPrecisionCounter(void) {}
uint16_t GetPrecisionCounter(void) { return fw_ticks += 12; }
uint16_t GetPrecisionCounterDelta(uint16_t start) { return GetPrecisionCounter() - start; }
uint16_t GetPrecisionCounterRaw(void) { return GetPrecisionCounter(); }
uint32_t GetTimestamp(void) { return fw_ticks++; }
void StartTimestamp(void) {}
void StopTimestamp(void) {}
void SpinDelay(int ms) {}
void SpinDelayUs(int us) {}
void SpinDelayUsPrecision(int us) {}
void WaitUS(uint32_t us) {}
void WaitMS(uint32_t ms) {}
void WaitTicks(uint32_t ticks) {}

// FPGA and board
void FpgaWriteConfWord(uint16_t v) {}
void FpgaSendCommand(uint16_t cmd, uint16_t v) {}
bool fw_memory_lost = false;

void FpgaDownloadAndGo_keep_EM(int bitstream_target) {
    static int loaded = -1;
    if (loaded == bitstream_target) {
        return;
    }
    if (loaded == -1) {
        uint32_t before = BigBuf_max_traceLen();
        BigBuf_free_keep_EM();
        fw_memory_lost = BigBuf_max_traceLen() != before;
    }
    loaded = bitstream_target;
    BigBuf_free_keep_EM();
    BigBuf_Clear_keep_EM();
}
void FpgaDownloadAndGo(int bitstream_target) { FpgaDownloadAndGo_keep_EM(bitstream_target); }
void FpgaDisableTracing(void) {}
void FpgaEnableTracing(void) {}
void FpgaResetBitstream(void) {}
void FpgaResetComInterface(void) {}
void FpgaUpdateFrameMode(uint8_t bits, bool rx_msb, bool tx_msb) {}
// Nothing but silence comes by DMA. The buffer has 16 bit samples.
static uint8_t *s_dma = NULL;
static size_t s_dma_size = 0;
static size_t s_dma_pos = 0;

bool FpgaSetupSscRxDmaRepeat(void *buf, uint16_t len) {
    s_dma = buf;
    s_dma_size = len * sizeof(uint16_t);
    s_dma_pos = 0;
    return true;
}

void *fw_dma_address(void) {
    s_dma_pos = (s_dma_pos + sizeof(uint16_t)) % s_dma_size;
    return s_dma + s_dma_pos;
}
bool FpgaSetupSscRxDmaSingle(void *buf, uint16_t len) { return true; }
void LFSetupFPGAForADC(int divisor, bool reader_field) {}
void lf_finalize(bool ledcontrol) {}
void lf_init(bool reader, bool simulate, bool ledcontrol) {}
void DoAcquisition_default(int trigger_threshold, bool verbose, bool ledcontrol) {}
void cotag_start_pulse(void) {}
void print_stack_usage(void) {}
void gpio_fpga_mod_feedback_setup(void) {}
void gpio_fpga_mod_only_setup(void) {}
void SetAdcMuxFor(int mux) {}
void AdcSetupRssiChannel(adc_rssi_ch_t ch) {}
void FpgaSetupSsc(uint16_t mode) {}
bool FpgaSetupSscDma(uint8_t *buf, uint16_t len) { return true; }
void FpgaDisableSscDma(void) {}
void LEDsoff(void) {}
void LED(int led, int ms) {}

void switch_off(void) {}
void hf_field_off(void) {}
int tearoff_hook(void) { return PM3_SUCCESS; }

volatile bool fw_coil = false;

bool fw_lf_clock(void) {
    return (fw_clock != NULL) ? fw_clock() : false;
}

// edges of the LF reader field, one per queued gap
static uint16_t s_gaps[1024];
static size_t s_gaps_len = 0;
static size_t s_gaps_pos = 0;
static bool s_in_frame = false;
static bool s_rising = false;

void fw_reader_gap(uint16_t ticks) {
    if (s_gaps_len < ARRAYLEN(s_gaps)) {
        s_gaps[s_gaps_len++] = ticks;
    }
}

void StartLoEdgeCapture(void) {}
void StopLoEdgeCapture(void) {}
void EnableLoEdgeCapture(void) {}
void ResetLoEdgeCapture(void) {}

lo_edge_t GetLoEdgeCaptureStatus(void) {
    // the rising edge that follows each falling edge
    if (s_rising) {
        s_rising = false;
        return LO_EDGE_RISING;
    }
    return (s_gaps_pos < s_gaps_len) ? LO_EDGE_FALLING : LO_EDGE_NO;
}

uint16_t GetLoEdgeCaptureFalling(void) {
    s_rising = true;
    return (s_gaps_pos < s_gaps_len) ? s_gaps[s_gaps_pos++] : 0;
}

uint16_t GetLoEdgeCaptureCount(void) {
    if (s_gaps_pos < s_gaps_len) {
        return 0;
    }
    s_gaps_pos = 0;
    s_gaps_len = 0;
    if (s_in_frame == false && fw_reader != NULL && fw_stop == false) {
        fw_reader();
    }
    // no edge for long, this ends a frame
    s_in_frame = (s_gaps_len > 0);
    return s_in_frame ? 0 : UINT16_MAX;
}

void fw_hitag_send(const uint8_t *frame, size_t bits) {
    fw_reader_gap(100 * 12);
    for (size_t i = 0; i < bits; i++) {
        bool bit = (frame[i / 8] >> (7 - i % 8)) & 1;
        fw_reader_gap((bit ? 28 : 20) * 12);
    }
}

// client
bool data_available(void) { return fw_stop; }
bool usb_check(void) { return true; }
bool usb_poll_validate_length(void) { return fw_stop; }
bool usb_read_ng_has_buffered_data(void) { return fw_stop; }
uint16_t usb_available_length(void) { return fw_stop; }
int receive_ng(PacketCommandNG *rx) { return PM3_ENODATA; }
void send_wtx(uint16_t wtx) {}
// FW_DEBUG=4 shows the messages of the firmware up to that level
static void debug_print(const char *text, va_list ap) {
    char line[400];
    vsnprintf(line, sizeof(line), text, ap);
    size_t used = strlen(fw_messages);
    snprintf(fw_messages + used, sizeof(fw_messages) - used, "%s\n", line);
    if (g_dbglevel > DBG_NONE) {
        fprintf(stderr, "%s\n", line);
    }
}

void DbprintfLogtext(const char *text, ...) {
    va_list ap;
    va_start(ap, text);
    debug_print(text, ap);
    va_end(ap);
}

void DbprintfExLogtext(uint32_t flags, const char *text, ...) {
    va_list ap;
    va_start(ap, text);
    debug_print(text, ap);
    va_end(ap);
}
void DbpLogtext(const char *text) { DbprintfLogtext("%s", text); }
void DbpStringEx(uint32_t flags, const char *src, size_t srclen) {
    if (g_dbglevel > DBG_NONE) {
        fprintf(stderr, "%.*s\n", (int)srclen, src);
    }
}
void Dbhexdump(int len, const uint8_t *d, bool ascii) {
    // a print reads what it prints
    volatile uint8_t sum = 0;
    for (int i = 0; i < len; i++) {
        sum += d[i];
    }
}

// flash memory
const void *fw_file = NULL;
size_t fw_file_len = 0;

int rdv40_spiffs_lazy_mount(void) { return 0; }
int rdv40_spiffs_lazy_unmount(void) { return 0; }
int rdv40_spiffs_lazy_mount_rollback(int changed) { return 0; }
int exists_in_spiffs(const char *filename) { return fw_file != NULL; }
uint32_t size_in_spiffs(const char *filename) { return fw_file_len; }

int rdv40_spiffs_read_as_filetype(const char *filename, uint8_t *dst, uint32_t size, RDV40SpiFFSSafetyLevel level) {
    memcpy(dst, fw_file, MIN(size, fw_file_len));
    return 0;
}

int rdv40_spiffs_write(const char *filename, const uint8_t *src, uint32_t size, RDV40SpiFFSSafetyLevel level) {
    Dbhexdump(size, src, false);
    return 0;
}

int rdv40_spiffs_append(const char *filename, const uint8_t *src, uint32_t size, RDV40SpiFFSSafetyLevel level) {
    return rdv40_spiffs_write(filename, src, size, level);
}

int reply_ng(uint16_t cmd, int8_t status, const uint8_t *data, size_t len) {
    fw_reply_cmd = cmd;
    fw_reply_status = status;
    fw_reply_len = MIN(len, sizeof(fw_reply_data));
    if (data != NULL) {
        memcpy(fw_reply_data, data, fw_reply_len);
    }
    return PM3_SUCCESS;
}

int reply_reason(uint16_t cmd, int8_t status, int8_t reason, const uint8_t *data, size_t len) {
    return reply_ng(cmd, status, data, len);
}

int reply_old(uint64_t cmd, uint64_t arg0, uint64_t arg1, uint64_t arg2, const void *data, size_t len) {
    return reply_ng(cmd, arg0, data, len);
}

int main(int argc, char *argv[]) {
    // one test per process: a sanitizer ends it with the first error
    for (const fw_test_t *t = fw_tests; t->name != NULL; t++) {
        if (argc == 2 && strcmp(argv[1], t->name) == 0) {
            if (getenv("FW_DEBUG") != NULL) {
                g_dbglevel = atoi(getenv("FW_DEBUG"));
            }
            BigBuf_initialize();
            t->run();
            printf("%s OK\n", t->name);
            return 0;
        }
        if (argc != 2) {
            printf("%s\n", t->name);
        }
    }
    return (argc == 2) ? 1 : 0;
}
