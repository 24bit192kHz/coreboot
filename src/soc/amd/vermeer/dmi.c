/* SPDX-License-Identifier: GPL-2.0-only */

/* The PSP trains the memory and leaves a copy of the modules' SPDs in the APOB. */

#include <amdblocks/smn.h>
#include <bootstate.h>
#include <cbmem.h>
#include <console/console.h>
#include <device/dram/ddr4.h>
#include <memory_info.h>
#include <smbios.h>
#include <soc/apob.h>
#include <string.h>
#include <types.h>

#define UMC_REG(channel, offset)	(0x50000 + (channel) * 0x100000 + (offset))
#define UMC_DRAM_CONFIG(channel)	UMC_REG(channel, 0x200)
#define  UMC_MEMORY_CLOCK_RATIO		0x7f	/* 33.3 MHz each */
#define UMC_CAPABILITIES_HI(channel)	UMC_REG(channel, 0xdf4)
#define  UMC_ECC_ENABLED		BIT(30)

/* The PSP also stores the serial and part number here, which breaks the checksum. */
#define SPD_COPY_OFFSET			80
#define SPD_COPY_SIZE			24

static enum cb_err add_module(const struct apob_memory_module *module)
{
	const uint32_t ratio = smn_read32(UMC_DRAM_CONFIG(module->channel)) &
			       UMC_MEMORY_CLOCK_RATIO;
	/* The ratio counts 33.3 MHz of the memory clock, and DDR moves data twice per clock. */
	const uint16_t mts = ratio * 200 / 3;
	struct dimm_attr_ddr4_st info;
	spd_ddr4_raw_data spd;

	memcpy(spd, module->spd, sizeof(spd));
	memset(&spd[SPD_COPY_OFFSET], 0, SPD_COPY_SIZE);

	if (spd_decode_ddr4(&info, spd) != SPD_STATUS_OK)
		return CB_ERR;

	return spd_add_smbios17_ddr4(module->channel, module->slot, mts, &info);
}

static void prepare_dmi(void *unused)
{
	const struct apob_memory_module *modules = vermeer_get_memory_modules();

	for (size_t i = 0; modules && i < VERMEER_MAX_MODULES; i++) {
		if (modules[i].present && add_module(&modules[i]) != CB_SUCCESS)
			printk(BIOS_ERR, "Invalid SPD in channel %u, slot %u\n",
			       modules[i].channel, modules[i].slot);
	}

	struct memory_info *info = cbmem_find(CBMEM_ID_MEMINFO);

	if (info)
		info->ecc_type = smn_read32(UMC_CAPABILITIES_HI(info->dimm[0].channel_num)) &
				 UMC_ECC_ENABLED ? MEMORY_ARRAY_ECC_SINGLE_BIT :
				 MEMORY_ARRAY_ECC_NONE;
}

BOOT_STATE_INIT_ENTRY(BS_WRITE_TABLES, BS_ON_ENTRY, prepare_dmi, NULL);
