# SPDX-License-Identifier: GPL-3.0-or-later
ifdef PS5_PAYLOAD_SDK
    include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
else
    $(error PS5_PAYLOAD_SDK is undefined)
endif
PROBE   := gta6-carnames-probe.elf
INSTALL := gta6-carnames.elf
INPLACE := gta6-carnames-inplace.elf
UNDO    := gta6-carnames-undo.elf
CFLAGS  := -std=gnu11 -Wall -Wextra -O2
all: $(PROBE) gta6-carnames-probe-quick.elf $(INSTALL) $(INPLACE) $(UNDO)
# The probe includes only common.h and tables.h, which have no write function: read only.
$(PROBE): probe.c common.h tables.h addresses.h names.h
	$(CC) $(CFLAGS) -o $@ probe.c
# The probe without its long steps (other labels, shared texts, the watch): one minute.
gta6-carnames-probe-quick.elf: probe.c common.h tables.h addresses.h names.h
	$(CC) $(CFLAGS) -DQUICK -Wno-unused-function -o $@ probe.c
# The installer, and the same without pointer changes: only texts that fit over the old one.
$(INSTALL): install.c common.h tables.h journal.h addresses.h install.h
	$(CC) $(CFLAGS) -o $@ install.c
$(INPLACE): install.c common.h tables.h journal.h addresses.h install.h
	$(CC) $(CFLAGS) -DINPLACE_ONLY -o $@ install.c
$(UNDO): undo.c common.h tables.h journal.h addresses.h
	$(CC) $(CFLAGS) -Wno-unused-function -o $@ undo.c
clean:
	rm -f $(PROBE) gta6-carnames-probe-quick.elf $(INSTALL) $(INPLACE) $(UNDO)
