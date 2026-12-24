/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/amd_pci_mmconf.h>
#include <amdblocks/cpu.h>
#include <cpu/amd/msr.h>
#include <cpu/cpu.h>
#include <cpu/x86/cache.h>
#include <cpu/x86/msr.h>
#include <device/device.h>
#include <soc/cpu.h>
#include <types.h>

static_assert(CONFIG_MAX_CPUS == 32, "Do not override MAX_CPUS.");

/*
 * After a reset, CR0.CD turns the cache off for one thread only. An OS that changes the MTRRs
 * of one thread at a time then leaves the other thread of the core running from the shared
 * caches with the old memory types, until cores see different data and wait for each other
 * forever. Both threads have to have their cache on when the bit gets set. They do, because
 * mp_init() waits until all of them have started before it initializes the first one.
 */
static void vermeer_cpu_init(struct device *cpu)
{
	msr_set(BU_CFG_MSR, COMBINE_CR0_CD);
	wbinvd();

	/* Every thread needs this, and the bootblock only did it for the first one. */
	enable_pci_mmconf();
	amd_cpu_init(cpu);
}

static struct device_operations cpu_dev_ops = {
	.init = vermeer_cpu_init,
};

static struct cpu_device_id cpu_table[] = {
	{ X86_VENDOR_AMD, VERMEER_B0_CPUID, CPUID_ALL_STEPPINGS_MASK },
	CPU_TABLE_END
};

static const struct cpu_driver zen_3 __cpu_driver = {
	.ops      = &cpu_dev_ops,
	.id_table = cpu_table,
};
