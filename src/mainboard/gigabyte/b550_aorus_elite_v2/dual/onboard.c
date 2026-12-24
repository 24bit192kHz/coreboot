/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * Names of the onboard devices, as the vendor BIOS gives them. Linux calls the network card eno1
 * because of its entry, and the network settings of an installed system use that name.
 */

#include <amdblocks/acpimmio.h>
#include <amdblocks/smbus.h>
#include <bootstate.h>
#include <device/device.h>
#include <device/pci_def.h>
#include <device/pci_ids.h>
#include <device/smbus_host.h>
#include <smbios.h>
#include <types.h>

#include "dual.h"

static int write_onboard_names(struct device *root, int *handle, unsigned long *current)
{
	static const struct {
		uint16_t vendor, device;
		uint8_t type;
		const char *name;
	} onboard[] = {
		{ PCI_VID_REALTEK, 0x8125, SMBIOS_DEVICE_TYPE_ETHERNET, "RTL8111E Giga LAN" },
		{ PCI_VID_AMD, PCI_DID_AMD_FAM17H_MODEL71H_HDA, SMBIOS_DEVICE_TYPE_SOUND,
		  "Realtek ALC1220" },
	};
	int len = 0;

	for (size_t i = 0; i < ARRAY_SIZE(onboard); i++) {
		const struct device *dev = dev_find_device(onboard[i].vendor, onboard[i].device,
							   NULL);
		if (is_dev_enabled(dev))
			len += smbios_write_type41(current, handle, onboard[i].name, 1, 0,
						   dev->upstream->secondary,
						   PCI_SLOT(dev->path.pci.devfn),
						   PCI_FUNC(dev->path.pci.devfn),
						   onboard[i].type);
	}
	return len;
}

static void prepare_handover(void *unused)
{
	all_devices->ops->get_smbios_data = write_onboard_names;

	/* 100 kHz as in the vendor BIOS instead of 400 kHz, for the sensor programs (gsa1.asl) */
	smbus_write8(SMBTIMING, 0xb0);
}

BOOT_STATE_INIT_ENTRY(BS_POST_DEVICE, BS_ON_EXIT, prepare_handover, NULL);
