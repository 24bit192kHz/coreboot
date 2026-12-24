/* SPDX-License-Identifier: GPL-2.0-only */

#include <acpi/acpi.h>
#include <amdblocks/cpu.h>
#include <amdblocks/smu.h>
#include <cbmem.h>
#include <commonlib/sort.h>
#include <console/console.h>
#include <cpu/x86/cache.h>
#include <cpu/x86/lapic.h>
#include <cpu/x86/mp.h>
#include <cpu/x86/msr.h>
#include <device/pci.h>
#include <soc/cpu.h>
#include <soc/dxio.h>
#include <soc/smu.h>
#include <static.h>
#include <string.h>
#include <types.h>
#include "chip.h"
#include "pcie.h"

#define PROC_NAME_STRING_MSR		0xc0010030
#define PROC_NAME_STRING_MSRS		6
#define DPM_CFG_MSR			0xc0011074
#define  DPM_CFG_LOCKED			(1ULL << 63)
#define DPM_WEIGHT_INDEX_MSR		0xc0011076
#define DPM_WEIGHT_DATA_MSR		0xc0011077
#define DPM_WEIGHTS			23

#define DC_BOOT_CALIBRATION_ARG		0x77
#define NBIO_CLOCK_HIGHEST		(3 << 16 | 0xffff)	/* of NBIO 3, the only one */
#define LINK_GEN4_X16			(16 << 4 | 4)
#define SMU_LOG_SIZE			(16 * KiB)

struct power_table {
	uint32_t cpu_limits[5];		/* 0 selects the values fused into the CPU. */
	uint32_t board_tdp;		/* W */
	uint32_t board_ppt;		/* W */
	uint32_t board_tdc;		/* A */
	uint32_t board_edc;		/* A */
	uint8_t reserved_24[0x30];
	uint32_t cpu_full_scale;	/* A */
	uint32_t cpu_offset;
	uint32_t soc_full_scale;	/* A */
	uint32_t soc_offset;
	uint8_t reserved_64[9];
	uint8_t fabric_freq_optimizer_dis;
	uint8_t fabric_latency_optimizer_dis;
	uint8_t reserved_6f[13];
	uint16_t thread_count;
	uint8_t reserved_7e[2];
	uint16_t apic_ids[256];
	uint8_t reserved_280[0x84];
} __packed;

_Static_assert(sizeof(struct power_table) == 0x304, "Unexpected power table size");

/* Every core needs these two from the SMU: for CPUID, and to estimate its own power. */
static uint32_t brand_string[2 * PROC_NAME_STRING_MSRS];
static uint64_t dpm_weights[DPM_WEIGHTS];

static enum cb_err smu(enum smu_message_id id, uint32_t arg)
{
	struct smu_payload payload = { .msg = { arg } };

	return send_smu_message(id, &payload);
}

static enum cb_err import_power_table(void)
{
	static struct power_table table __aligned(64);
	const struct soc_amd_vermeer_config *config = config_of_soc();
	uint32_t apic_ids[CONFIG_MAX_CPUS];
	void *log = cbmem_add(CBMEM_ID_AMD_SMU_LOG, SMU_LOG_SIZE);

	if (!log)
		return CB_ERR;
	memset(log, 0, SMU_LOG_SIZE);

	table.board_tdp = config->tdp_w;
	table.board_ppt = config->ppt_w;
	table.board_tdc = config->tdc_a;
	table.board_edc = config->edc_a;
	table.cpu_full_scale = config->cpu_full_scale_a;
	table.soc_full_scale = config->soc_full_scale_a;
	table.fabric_freq_optimizer_dis = 1;
	table.fabric_latency_optimizer_dis = 1;

	table.thread_count = acpi_get_cpu_apic_ids(apic_ids, ARRAY_SIZE(apic_ids));
	bubblesort((int *)apic_ids, table.thread_count, NUM_ASCENDING);
	memset(table.apic_ids, 0xff, sizeof(table.apic_ids));
	for (size_t i = 0; i < table.thread_count; i++)
		table.apic_ids[i] = apic_ids[i];
	wbinvd();

	if (smu(SMC_MSG_SET_TABLE_ADDRESS, (uintptr_t)&table) ||
	    smu(SMC_MSG_IMPORT_POWER_TABLE, sizeof(table)))
		return CB_ERR;

	/* The SMU writes there while the OS runs. coreboot doesn't read it. */
	return smu(SMC_MSG_SET_LOG_ADDRESS, (uintptr_t)log);
}

static enum cb_err read_core_data(void)
{
	for (size_t i = 0; i < ARRAY_SIZE(brand_string); i++) {
		struct smu_payload payload = { .msg = { i } };

		if (send_smu_message(SMC_MSG_GET_BRAND_STRING, &payload))
			return CB_ERR;
		brand_string[i] = payload.msg[0];
	}

	for (size_t i = 0; i < ARRAY_SIZE(dpm_weights); i++) {
		struct smu_payload payload = { .msg = { i } };

		if (send_smu_message(SMC_MSG_GET_DPM_WEIGHT, &payload))
			return CB_ERR;
		dpm_weights[i] = (uint64_t)payload.msg[1] << 32 | payload.msg[0];
	}

	return CB_SUCCESS;
}

static void write_core_data(void *unused)
{
	for (size_t i = 0; i < PROC_NAME_STRING_MSRS; i++)
		msr_write(PROC_NAME_STRING_MSR + i,
			  (uint64_t)brand_string[2 * i + 1] << 32 | brand_string[2 * i]);

	/* The threads of a core share the weights. */
	if (initial_lapicid() % get_threads_per_core())
		return;

	msr_unset(DPM_CFG_MSR, DPM_CFG_LOCKED);
	for (size_t i = 0; i < ARRAY_SIZE(dpm_weights); i++) {
		msr_write(DPM_WEIGHT_INDEX_MSR, i);
		msr_write(DPM_WEIGHT_DATA_MSR, dpm_weights[i]);
	}
	msr_set(DPM_CFG_MSR, DPM_CFG_LOCKED);
}

static enum cb_err enable_features(void)
{
	const uint32_t features =
		SMU_FEATURE_DATA_CALCULATION | SMU_FEATURE_PPT | SMU_FEATURE_TDC |
		SMU_FEATURE_THERMAL | SMU_FEATURE_PRECISION_BOOST | SMU_FEATURE_EDC |
		SMU_FEATURE_CSTATE_BOOST | SMU_FEATURE_PROCHOT | SMU_FEATURE_CORE_CLOCK_DPM |
		SMU_FEATURE_FABRIC_CLOCK_DPM | SMU_FEATURE_LCLK_DPM |
		SMU_FEATURE_SOCCLK_DEEP_SLEEP | SMU_FEATURE_LCLK_DEEP_SLEEP |
		SMU_FEATURE_SYSHUBCLK_DEEP_SLEEP | SMU_FEATURE_DF_CSTATES |
		SMU_FEATURE_CLOCK_GATING | SMU_FEATURE_CPPC | SMU_FEATURE_CPPC_PREFERRED_CORES;

	/* The calibration needs all cores awake. */
	if (smu(SMC_MSG_ENABLE_FEATURES, features) ||
	    smu(SMC_MSG_DC_BOOT_CALIBRATION, DC_BOOT_CALIBRATION_ARG) ||
	    smu(SMC_MSG_FLL_BOOT_CALIBRATION, 0))
		return CB_ERR;

	return smu(SMC_MSG_ENABLE_FEATURES, SMU_FEATURE_CORE_C6);
}

/* Only this link is faster than the I/O clock that the SMU chooses by itself. */
static bool has_gen4_x16_link(void)
{
	size_t count;
	const struct vermeer_pcie_port *ports = mainboard_get_pcie_ports(&count);

	for (size_t i = 0; i < count; i++) {
		const struct device *root = pcidev_path_on_root(ports[i].devfn);

		if (!is_dev_enabled(root))
			continue;

		const unsigned int cap = pci_find_capability(root, PCI_CAP_ID_PCIE);

		if ((pci_read_config16(root, cap + PCI_EXP_LNKSTA) &
		     (LINK_STATUS_SPEED | LINK_STATUS_WIDTH)) == LINK_GEN4_X16)
			return true;
	}
	return false;
}

/* Until then all cores run at the clock that they have after a reset. */
void vermeer_start_power_management(void)
{
	if (import_power_table() || read_core_data() ||
	    mp_run_on_all_cpus_synchronously(write_core_data, NULL) || enable_features() ||
	    (has_gen4_x16_link() && smu(SMC_MSG_SET_NBIO_CLOCK, NBIO_CLOCK_HIGHEST)))
		printk(BIOS_ERR, "The SMU didn't start the power management\n");
}
