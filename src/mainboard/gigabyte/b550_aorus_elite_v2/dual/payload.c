/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * The default payload is GRUB alone. Linux starts 4 s earlier than with a UEFI below GRUB, but
 * the graphics card shows no picture before Linux has its driver.
 * CMOS bank 1 index 0xee asks for the UEFI: 'U' starts it, 'M' also opens its menu. It counts for
 * one boot only, like the switch that started us.
 */

#include <cbfs.h>
#include <console/console.h>
#include <device/device.h>
#include <device/pci_def.h>
#include <device/pci_ids.h>
#include <device/pci_ops.h>
#include <program_loading.h>

#include "dual.h"

#define PAYLOAD_CHOICE_IDX	0xee
#define UEFI			"fallback/uefi"

/*
 * coreboot routes the legacy VGA addresses to the graphics card. Nobody runs the card's VGA ROM
 * here, but Linux takes the routing as a sign that there is one at 0xc0000.
 */
static void no_legacy_vga(void)
{
	const struct device *card = dev_find_class(PCI_CLASS_DISPLAY_VGA << 8, NULL);

	if (card)
		pci_and_config16(card->upstream->dev, PCI_BRIDGE_CONTROL,
				 ~(PCI_BRIDGE_CTL_VGA | PCI_BRIDGE_CTL_VGA16));
}

int prog_locate_hook(struct prog *prog)
{
	if (prog_type(prog) != PROG_PAYLOAD)
		return 0;

	const uint8_t choice = cmos_bank1_read(PAYLOAD_CHOICE_IDX);

	if (choice != 'U' && choice != 'M') {
		no_legacy_vga();
		return 0;
	}
	/* The UEFI itself clears the request for its menu */
	if (choice == 'U')
		cmos_bank1_write(PAYLOAD_CHOICE_IDX, 0);
	if (cbfs_file_exists(UEFI))
		prog->name = UEFI;
	else
		printk(BIOS_WARNING, "No " UEFI " in CBFS, using the default payload\n");
	return 0;
}
