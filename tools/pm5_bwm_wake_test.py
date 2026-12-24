#!/usr/bin/env python3
# Copyright (C) Proxmark3 contributors. See AUTHORS.md for details.
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.

"""Test the PM5 replies over the BWM link against a module that light-sleeps and loses bytes while it wakes."""

import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile


TICKS = '''
#include "common.h"
uint32_t GetTickCount(void);
uint32_t GetTickCountDelta(uint32_t start);
void SpinDelay(int ms);
'''

DBPRINT = '''
#include "common.h"
#include "ansi.h"
void Dbprintf(const char *fmt, ...);
'''

PREAMBLE = r'''
#include <stdio.h>
#include <string.h>
#include "bwm_forward.h"
#include "bwm_frame.h"
#include "bwm_uart_at32.h"
#include "bwm_wifi.h"
#include "dbprint.h"
#include "ticks_apis.h"

#define AWAKE_US   2000000   // the module may sleep this long after the last byte
#define BYTE_US    7         // 1.5 Mbaud
#define ANSWER_US  1000

int g_dbglevel = 0;

static uint64_t now_us, link_us, awake_at_us;
static uint32_t wake_us;
static bool sleeps, waking, dead;

static uint8_t to_host[1024];
static size_t to_host_len, to_host_read;
static uint64_t to_host_at_us;

static uint8_t rx[8192];
static size_t rx_len;
static unsigned delivered, wrong, lost_bytes;

uint32_t GetTickCount(void) {
    now_us += 5;
    return now_us / 1000;
}
uint32_t GetTickCountDelta(uint32_t start) { return GetTickCount() - start; }
void SpinDelay(int ms) { now_us += ms * 1000; }
void Dbprintf(const char *fmt, ...) { (void)fmt; }

static void answer(uint8_t hdr1, uint8_t hdr2, uint16_t cmd, const uint8_t *data, uint16_t len) {
    uint8_t f[64] = {hdr1, hdr2, cmd & 0xFF, cmd >> 8, len & 0xFF, len >> 8};
    if (len) memcpy(f + 6, data, len);
    uint16_t crc = bwm_crc16(f, 6 + len, BWM_CRC16_INIT);
    f[6 + len] = crc & 0xFF;
    f[7 + len] = crc >> 8;
    if (to_host_read == to_host_len) to_host_read = to_host_len = 0;
    memcpy(to_host + to_host_len, f, 8 + len);
    to_host_len += 8 + len;
    to_host_at_us = now_us + ANSWER_US;
}

static uint8_t expected;

static void module_parse(void) {
    while (rx_len) {
        size_t skip = 0;
        while ((skip < rx_len) && (rx[skip] != BWM_HDR_HOST_CMD_1)) skip++;
        memmove(rx, rx + skip, rx_len -= skip);
        if (rx_len < 8) return;
        uint16_t cmd = rx[2] | (rx[3] << 8), len = rx[4] | (rx[5] << 8);
        if (rx_len < (size_t)len + 8) return;
        if (bwm_crc16(rx, len + 6, BWM_CRC16_INIT) == (rx[len + 6] | (rx[len + 7] << 8))) {
            const uint8_t one = 1;
            if (cmd == BWM_CMD_GET_SYS_READY_STATUS) {
                answer(BWM_HDR_SLAVE_RESP_1, BWM_HDR_SLAVE_RESP_2, cmd, &one, 1);
            } else if (cmd == BWM_CMD_SEND_FORWARD_DATA) {
                answer(BWM_HDR_SLAVE_RESP_1, BWM_HDR_SLAVE_RESP_2, cmd, NULL, 0);
                delivered++;
                if ((len != 2025) || (rx[6] != expected)) wrong++;
            }
        }
        memmove(rx, rx + len + 8, rx_len -= len + 8);
    }
}

static void module_byte(uint8_t b) {
    now_us += BYTE_US;
    if (dead) return;
    if (sleeps && !waking && (now_us - link_us > AWAKE_US)) {
        waking = true;
        awake_at_us = now_us + wake_us;
        rx_len = 0;
    }
    if (waking && (now_us < awake_at_us)) {
        lost_bytes++;
        return;
    }
    waking = false;
    link_us = now_us;
    if (rx_len < sizeof(rx)) rx[rx_len++] = b;
    module_parse();
}

static void bwm_uart_write_raw(const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) module_byte(data[i]);
}

uint32_t bwm_uart_get_baud(void) { return BWM_UART_BAUD_FAST; }
void bwm_uart_set_baud(uint32_t baud) { (void)baud; }

uint16_t bwm_uart_rx_available(void) {
    now_us++;
    return (now_us >= to_host_at_us) ? to_host_len - to_host_read : 0;
}

uint32_t bwm_uart_read(uint8_t *data, size_t len) {
    uint32_t n = 0;
    while ((n < len) && (to_host_read < to_host_len)) data[n++] = to_host[to_host_read++];
    return n;
}

static volatile uint32_t s_last_traffic_tick = 0;
static volatile bool s_tx_ever = false;
'''

TEST = r'''
static uint8_t reply[2025];

static void quiet(uint32_t ms) {
    now_us += (uint64_t)ms * 1000;
    bwm_fwd_pump();
}

// A request of a client: the module is awake, the PM5 answers after silence_ms.
static int replies(const char *name, uint32_t silence_ms, uint32_t wake_ms) {
    enum { COUNT = 20 };
    sleeps = wake_ms != 0;
    wake_us = wake_ms * 1000;
    delivered = wrong = 0;
    for (unsigned i = 0; i < COUNT; i++) {
        waking = false;
        link_us = now_us;
        quiet(silence_ms);
        memset(reply, ++expected, sizeof(reply));
        bwm_fwd_writebuffer_sync(reply, sizeof(reply));
        quiet(5);
    }
    bool ok = (delivered == COUNT) && (wrong == 0);
    printf("%s %s: %u of %u replies arrived, %u wrong\n", ok ? "ok " : "RED", name, delivered, COUNT, wrong);
    return ok ? 0 : 1;
}

int main(void) {
    int failures = 0;
    failures += replies("no light sleep", 2900, 0);
    failures += replies("module still awake", 1500, 50);
    failures += replies("back to back", 0, 50);
    failures += replies("wakes in 3 ms", 2900, 3);
    failures += replies("wakes in 15 ms", 2900, 15);
    failures += replies("wakes in 60 ms", 2900, 60);
    failures += replies("wakes in 150 ms", 2900, 150);

    // What a client sends meanwhile is not lost.
    const uint8_t request[3] = {0xA1, 0xA2, 0xA3};
    sleeps = true;
    waking = false;
    wake_us = 15000;
    link_us = now_us;
    quiet(2900);
    answer(BWM_HDR_SLAVE_BCAST_1, BWM_HDR_SLAVE_BCAST_2, BWM_CMD_DATA_FORWARD, request, sizeof(request));
    bwm_fwd_writebuffer_sync(reply, sizeof(reply));
    quiet(5);
    uint8_t got[3] = {0};
    if ((bwm_fwd_rxdata_available() != 3) || (bwm_read_ng(got, 3) != 3) || memcmp(got, request, 3)) {
        printf("RED the request of a client was lost\n");
        failures++;
    }

    // A dead module must not hold up the PM5 for long.
    dead = true;
    quiet(6000);
    uint32_t start = GetTickCount();
    bwm_fwd_writebuffer_sync(reply, sizeof(reply));
    uint32_t held_up = GetTickCountDelta(start);
    if (held_up > 500) {
        printf("RED a dead module held up the reply for %u ms\n", held_up);
        failures++;
    }
    printf("BWM wake test: %s\n", failures ? "RED" : "OK");
    return failures ? 1 : 0;
}
'''


def function(text, marker):
    start = text.index(marker)
    return text[start:text.index("\n}\n", start) + 3]


def main():
    root = Path(__file__).resolve().parent.parent
    armsrc = root / "armsrc"
    uart = (armsrc / "bwm_uart_at32.c").read_text(encoding="utf-8")
    link = "".join(function(uart, marker) for marker in (
        "bool bwm_uart_idle(", "int bwm_uart_write(", "void bwm_uart_wake_next(") if marker in uart)
    with tempfile.TemporaryDirectory(prefix="bwm-wake-test-") as directory:
        # Copies, because armsrc has its own string.h and headers of the hardware.
        build = Path(directory)
        for name in ("bwm_forward", "bwm_frame", "bwm_wifi"):
            shutil.copy(armsrc / (name + ".c"), build)
            shutil.copy(armsrc / (name + ".h"), build)
        shutil.copy(armsrc / "bwm_uart_at32.h", build)
        (build / "ticks_apis.h").write_text(TICKS, encoding="utf-8")
        (build / "dbprint.h").write_text(DBPRINT, encoding="utf-8")
        (build / "test.c").write_text(PREAMBLE + link + TEST, encoding="utf-8")
        executable = build / ("bwm_wake_test.exe" if os.name == "nt" else "bwm_wake_test")
        command = shlex.split(os.environ.get("CC", "cc")) + ["-std=gnu99", "-O2", "-Wall", "-Wextra", "-Werror"]
        command += ["-DWITH_BWM_FORWARD", "-I" + str(root / "include"), "-I" + str(root / "common")]
        command += [str(build / name) for name in ("test.c", "bwm_forward.c", "bwm_frame.c", "bwm_wifi.c")]
        subprocess.run(command + ["-o", str(executable)], check=True)
        raise SystemExit(subprocess.run([str(executable)]).returncode)


if __name__ == "__main__":
    main()
