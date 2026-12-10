# SPDX-License-Identifier: GPL-3.0-or-later
ifdef PS5_PAYLOAD_SDK
    include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
else
    $(error PS5_PAYLOAD_SDK is undefined)
endif
PROBE  := gta6-carnames-probe.elf
CFLAGS := -std=gnu11 -Wall -Wextra -O2
all: $(PROBE)
# The probe includes only common.h, which has no write function: read only.
$(PROBE): probe.c common.h addresses.h names.h
	$(CC) $(CFLAGS) -o $@ probe.c
clean:
	rm -f $(PROBE)
