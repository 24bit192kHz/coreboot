/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * Reports the memory settings this boot runs with, and keeps the saved training in use.
 * Nothing here changes the settings.
 *
 * XMP needs no code in coreboot on this board. AMD's ABL runs before the first x86 instruction
 * and does all of it (read from the Vermeer ABL in Gigabyte's F20c image):
 *  - It takes speed and timings from the APCB in flash that the stock setup wrote (BIOS
 *    directory entry 0x60), as long as CMOS bank 1 bytes 6 and 7 hold 5a a5.
 *  - With the Overclock token (593292be) set it copies CMOS byte 4 to register 1 of the
 *    NCT3933 at SMBus address 0x2a before it trains the DRAM. This is APCB type 0x33,
 *    "01 01 01 72 73 04 .. 00 2a 01 01 01". The register offsets the DRAM regulator.
 *  - CMOS byte 5 counts failed trainings. At 3 (token e5325c7b) ABL clears bytes 6 and 7 and
 *    resets, and without them it uses the default settings.
 * Gigabyte's GenericComponentPei stores every value it writes to that register in CMOS byte 4
 * and clears byte 5. With this board's 1.35 V XMP profile the value is 0x0f.
 *
 * So those bytes must be left alone, by coreboot and by everything it starts.
 *
 * ABL can take the training from flash instead of repeating it, which saves 6 s. It only does so
 * if the firmware confirmed the last start in CMOS byte 0x0d. ABL sets the "restoring" bit before
 * it restores, so a start that hangs there is followed by a full training. That one clears the
 * byte: then the copy in flash is out of date, and only the vendor firmware renews it.
 */

#include <amdblocks/acpimmio.h>
#include <amdblocks/smn.h>
#include <bootstate.h>
#include <console/console.h>
#include <device/smbus_host.h>
#include <types.h>

#include "dual.h"

#define CMOS_DRAM_VOLTAGE	0x04
#define CMOS_ABL_FAILS		0x05
#define CMOS_ABL_MARK0		0x06	/* 0x5a */
#define CMOS_ABL_MARK1		0x07	/* 0xa5 */

#define CMOS_ABL_TRAINING	0x0d
#define   TRAINING_RESTORING	BIT(0)
#define   TRAINING_SAVED	BIT(2)

#define NCT3933_ADDR		0x15	/* 0x2a with the direction bit, as ABL and F20c write it */
#define NCT3933_OUT1		0x01

#define UMC_DRAM_CONFIG(ch)	(0x50200 + (ch) * 0x100000)
#define UMC_RATIO_MASK		0x7f
#define RATIO_DDR4_2666		0x28

static void confirm_training(void)
{
	const uint8_t state = cmos_bank1_read(CMOS_ABL_TRAINING);

	if (state & TRAINING_SAVED)
		cmos_bank1_write(CMOS_ABL_TRAINING, state & ~TRAINING_RESTORING);
	printk(BIOS_INFO, "RAM: %s, training state %02x -> %02x\n",
	       state & TRAINING_SAVED ? "training from flash" : "fully trained",
	       state, cmos_bank1_read(CMOS_ABL_TRAINING));
}

static void report_ram(void *unused)
{
	const unsigned int a = smn_read32(UMC_DRAM_CONFIG(0)) & UMC_RATIO_MASK;
	const unsigned int b = smn_read32(UMC_DRAM_CONFIG(1)) & UMC_RATIO_MASK;
	const uint8_t wanted = cmos_bank1_read(CMOS_DRAM_VOLTAGE);
	const bool stored = cmos_bank1_read(CMOS_ABL_MARK0) == 0x5a &&
			    cmos_bank1_read(CMOS_ABL_MARK1) == 0xa5;
	const int step = do_smbus_read_byte((uintptr_t)acpimmio_smbus, NCT3933_ADDR,
					    NCT3933_OUT1);

	printk(BIOS_INFO, "RAM: DDR4-%u/%u, %s settings, CMOS voltage %02x, failed trainings %u\n",
	       a * 200 / 3, b * 200 / 3, stored ? "stored" : "default", wanted,
	       cmos_bank1_read(CMOS_ABL_FAILS));
	confirm_training();
	if (step < 0) {
		printk(BIOS_WARNING, "RAM: voltage chip does not answer (%d)\n", step);
		return;
	}
	printk(BIOS_INFO, "RAM: voltage register %02x\n", step);
	if (stored && step != wanted)
		printk(BIOS_WARNING, "RAM: voltage register does not match CMOS\n");
	if (a > RATIO_DDR4_2666 && !step)
		printk(BIOS_WARNING, "RAM: fast settings at the default voltage\n");
}
BOOT_STATE_INIT_ENTRY(BS_WRITE_TABLES, BS_ON_ENTRY, report_ram, NULL);
