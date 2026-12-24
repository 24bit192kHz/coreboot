## SPDX-License-Identifier: GPL-2.0-only

all-y += crumbs.c
all-$(CONFIG_CONSOLE_SPI_FLASH) += flash_log.c
bootblock-y += hang_guard.c
bootblock-y += start_watch.c
bootblock-y += ../../../../soc/amd/common/block/smbus/smbus.c
ramstage-y += onboard.c
ramstage-y += payload.c
ramstage-y += pump.c
ramstage-y += ram.c
ramstage-$(CONFIG_B550_CPU_TUNING) += tuning.c
smm-y += smihandler.c

# The boot switch copies this to DRAM and starts it at its last 16 bytes. The AMD firmware stays
# where the vendor put it.
$(objcbfs)/bootblock.bin: $(objcbfs)/bootblock_fixed_data.elf
	$(OBJCOPY_bootblock) -O binary -R .data -R .bss $< $@

add_bootblock = $(CBFSTOOL) $(1) write -u -r BIOS_BIN -f $(2) --fill-upward

$(obj)/cpu_microcode_a212.bin: $(call strip_quotes,$(CONFIG_B550_VENDOR_IMAGE))
	python3 -I $(src)/mainboard/$(MAINBOARDDIR)/dual/extract_microcode.py --vendor $< \
		--revision 0xa212 --output $@

cbfs-files-y += cpu_microcode_a212.bin
cpu_microcode_a212.bin-file := $(obj)/cpu_microcode_a212.bin
cpu_microcode_a212.bin-type := microcode
cpu_microcode_a212.bin-align := 16
