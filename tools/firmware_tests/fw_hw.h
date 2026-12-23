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
// Stands in for the FPGA, GPIO and watchdog headers of the AT91, so that the
// firmware sources compile for the host as they are. Included before them.
//-----------------------------------------------------------------------------

#ifndef FW_HW_H__
#define FW_HW_H__

#define _FPGA_HW_AT91_H_
#define _GPIO_HW_AT91_H
#define __WDT_HW_AT91_H__
#define _ADC_RSSI_HW_AT91_H

// attributes the host compiler does not have
#define long_call
#define target(x)

#include "common.h"
#include "config_gpio.h"

// samples the FPGA received, supplied by the test
uint8_t fw_rx_sample(void);
// the firmware sends a sample
void fw_tx_sample(uint8_t sample);
// one more sample in the DMA buffer
void *fw_dma_address(void);
// carrier clock of the LF field, supplied by the test
bool fw_lf_clock(void);
extern volatile bool fw_coil;

#define FW_NOP(name) static inline void name(void) {}

static inline bool FPGA_SSC_RX_Ready(void) { return true; }
static inline bool FPGA_SSC_TX_Ready(void) { return true; }
static inline bool FPGA_SSC_TX_Done(void) { return true; }
static inline bool FPGA_SSC_DMA_RX_Done(void) { return true; }
static inline uint32_t FPGA_SSC_RX_Value(void) { return fw_rx_sample(); }
static inline void FPGA_SSC_TX_Value(uint32_t v) { fw_tx_sample(v); }
static inline uint32_t *FPGA_SSC_DMA_RX_Current_Address(void) { return fw_dma_address(); }
static inline uint16_t FPGA_SSC_DMA_RX_Remaining_Count(void) { return 0; }
static inline bool FPGA_SSC_DMA_RX_Primary_Done(void) { return true; }
static inline bool FPGA_SSC_DMA_RX_Secondary_Done(void) { return true; }
static inline void FPGA_SSC_DMA_RX_Refresh_Repeat(void *buf, uint16_t len) {}
static inline void FPGA_SSC_DMA_RX_Refresh_Single(void *buf, uint16_t len) {}
static inline void FPGA_SSC_DMA_RX_Refresh_Both(void *buf, uint16_t len) {}
static inline void FPGA_SSC_DMA_RX_Refresh_Secondary(void *buf, uint16_t len) {}
FW_NOP(FPGA_SSC_TX_Clear)
FW_NOP(FPGA_SSC_DMA_RX_Disable)
FW_NOP(FPGA_SSC_DMA_RX_Enable)

static inline bool Gpio_Button_Read(void) { return true; } // active low
static inline bool Gpio_SSC_DIN_Read(void) { return false; }
static inline bool Gpio_SSC_FRAME_Read(void) { return false; }
static inline bool Gpio_SSC_CLK_Read(void) { return fw_lf_clock(); }
static inline bool Gpio_FPGA_NINIT_Read(void) { return true; }
static inline bool Gpio_FPGA_DONE_Read(void) { return true; }
FW_NOP(Gpio_LED_A_High)
FW_NOP(Gpio_LED_A_Low)
FW_NOP(Gpio_LED_A_Inv)
FW_NOP(Gpio_LED_B_High)
FW_NOP(Gpio_LED_B_Low)
FW_NOP(Gpio_LED_B_Inv)
FW_NOP(Gpio_LED_C_High)
FW_NOP(Gpio_LED_C_Low)
FW_NOP(Gpio_LED_C_Inv)
FW_NOP(Gpio_LED_D_High)
FW_NOP(Gpio_LED_D_Low)
FW_NOP(Gpio_LED_D_Inv)
// kept apart, so that a sample is read before it is sent
static inline void Gpio_SSC_DOUT_High(void) { fw_coil = true; }
static inline void Gpio_SSC_DOUT_Low(void) { fw_coil = false; }

static inline void WDT_HIT(void) {}

// a reader is always near
#include "rssi_apis.h"
static inline void AdcRssiConversionStart(void) {}
static inline bool AdcRssiDataReady(adc_rssi_ch_t ch) { return true; }
static inline uint32_t AdcRssiDataRead(adc_rssi_ch_t ch) { return 1023; }
static inline uint32_t AdcRssiDataToMilliVolt(uint16_t data, adc_rssi_ch_t ch) { return 30000; }
static inline uint32_t AdcRssiAvgToMilliVolt(adc_rssi_ch_t ch) { return 30000; }

#endif // FW_HW_H__
