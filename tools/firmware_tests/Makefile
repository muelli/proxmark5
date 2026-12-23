# Runs firmware functions on the host, with the address sanitizer.
# Linux only: BigBuf is placed with linker options.
ROOTPATH = ../..
ARM = $(ROOTPATH)/common_arm
MYSRCPATHS = $(ROOTPATH)/armsrc $(ROOTPATH)/common $(ROOTPATH)/common/crapto1 $(ROOTPATH)/common/mbedtls $(ROOTPATH)/common/hitag2
MYINCLUDES = -I. -I$(ROOTPATH)/armsrc -I$(ROOTPATH)/include -I$(ROOTPATH)/common -I$(ROOTPATH)/common_fpga -I$(ROOTPATH)/common/hitag2 -I$(ROOTPATH)/common/lz4
MYINCLUDES += -I$(ARM) $(patsubst %/,-I%,$(wildcard $(ARM)/*/))
# the USB device stack of the PM5
MYINCLUDES += $(patsubst %,-I$(ROOTPATH)/armlib/%,at32_usb at32_usb/usb_drivers/inc at32_usb/usbd_class/cdc at32_sys at32_sys/drivers/inc at32_sys/cmsis/cm4/core_support at32_sys/cmsis/cm4/device_support)

# the firmware of the RDV4, it has the smaller buffers
MYDEFS = -DON_DEVICE -DRDV4 -DCHIP_AT91SAM7S -DWITH_SMARTCARD -DWITH_FLASH -DWITH_LF -DWITH_HITAG -DWITH_EM4x50 -DWITH_EM4x70
MYDEFS += -DWITH_ISO15693 -DWITH_LEGICRF -DWITH_ISO14443b -DWITH_ISO14443a -DWITH_ICLASS -DWITH_SEOS -DWITH_FELICA -DWITH_NFCBARCODE
MYDEFS += -DLZ4_MEMORY_USAGE=8 -DLZ4_HEAPMODE=0 -DMBEDTLS_SHA1_PROCESS_ALT -DMBEDTLS_SHA256_SMALLER

# what the default build leaves
BIGBUF_SIZE = 31168
MYDEFS += -DFW_BIGBUF_SIZE=$(BIGBUF_SIZE)

# the firmware is written for 32 bit and reads unaligned words
SANITIZE = -fsanitize=address,undefined -fno-sanitize=alignment,shift
MYCFLAGS = -include fw_hw.h -g -O1 -std=gnu99 -w -fcommon -fno-pie -U_FORTIFY_SOURCE $(SANITIZE) -fno-sanitize-recover=undefined

# linked when a test needs them and does not include them itself
FIRMWARE = BigBuf.c util.c iso14443a.c mifareutil.c desfire_crypto.c cmac_calc.c secc.c hitag_common.c hitag2_crypto.c lfdemod.c crc.c crc16.c crc32.c commonutil.c generator.c crypto1.c
FIRMWARE += frozen.c string.c nprintf.c mifaresim.c iso15693.c optimized_cipher.c iclass_elite.c iclass_ikeys.c
FIRMWARE += aes.c des.c cmac.c cipher.c cipher_wrap.c sha1.c sha1_process.c sha256.c sha512.c md5.c platform_util.c

MYSRCS = fw_test.c $(FIRMWARE)
BINS = $(patsubst %.c,%,$(wildcard test_*.c))

include $(ROOTPATH)/Makefile.host

# variables that nobody set hold large values, with gcc 12 or clang 8 and later
CFLAGS += $(shell echo "int main(void) { return 0; }" | $(CC) -ftrivial-auto-var-init=pattern -xc - -o /dev/null 2>/dev/null && echo -ftrivial-auto-var-init=pattern)

FIRMWARE_OBJS = $(FIRMWARE:%.c=$(OBJDIR)/%.o)

$(OBJDIR)/firmware.a: $(FIRMWARE_OBJS)
	$(info [=] AR $(notdir $@))
	$(Q)$(AR) $@ $^

# fw_test.o comes before the firmware, what it defines replaces the original.
# A function that is still missing is one no test calls: it would crash there.
$(BINS:%=$(BINDIR)/%): $(BINDIR)/%: $(OBJDIR)/%.o $(OBJDIR)/fw_test.o $(OBJDIR)/firmware.a
	$(info [=] LD $(notdir $@))
	$(Q)$(CC) $(SANITIZE) -no-pie $^ -o $@ -Wl,-z,muldefs -Wl,--unresolved-symbols=ignore-all -Wl,--defsym,_stack_start=__bss_end__+$(BIGBUF_SIZE)

# every test in a process of its own, see fw_test.c
check: all
	$(Q)$(foreach b,$(BINS),for t in $$(./$(b)); do ./$(b) $$t > $(OBJDIR)/$(b).log 2>&1 || { echo "$(b) $$t FAILED"; cat $(OBJDIR)/$(b).log; exit 1; }; echo "$(b) $$t OK"; done;) true
	@echo "All firmware tests passed"

.PHONY: check
