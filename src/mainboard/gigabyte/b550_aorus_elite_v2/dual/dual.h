/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef B550_DUAL_H
#define B550_DUAL_H

#include <types.h>

/* One bit each in CMOS bank 1, 0xe8 (how far the boot got) and 0xe9 (what was found). */
enum milestone {
	MS_BOOTBLOCK,
	MS_ROMSTAGE,
	MS_RAMSTAGE,
	MS_PCI_ENUMERATED,
	MS_DEVICES_READY,
	MS_TABLES_WRITTEN,
	MS_PAYLOAD_LOADED,
	MS_PAYLOAD_START,

	MS_SLOT_DEVICE,
	MS_M2_DEVICE,
	MS_CHIPSET_DEVICE,
	MS_USB_FIRMWARE,
};

uint8_t cmos_bank1_read(uint8_t idx);
void cmos_bank1_write(uint8_t idx, uint8_t value);
void print_previous_post_codes(void);
void set_milestone(enum milestone milestone);
void count_unlogged_line(void);
void hang_guard_start(void);
void start_watch_answer(void);

#endif
