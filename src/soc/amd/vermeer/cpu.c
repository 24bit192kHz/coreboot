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
#include "core_msr.h"

static_assert(CONFIG_MAX_CPUS == 32, "Do not override MAX_CPUS.");

/* What the vendor firmware changes on every core */
static const struct {
	uint32_t msr;
	uint64_t clear;
	uint64_t set;
} core_settings[] = {
	{ HWCR_MSR, 0, EFF_FREQ_READ_ONLY_LOCK | UNKNOWN(32) },
	/* A core that waits 2.7 s for an answer causes a fatal machine check. */
	{ CPU_WATCHDOG_MSR, CPU_WDT_MASK,
	  CPU_WDT_EN | CPU_WDT_COUNT_SEL(CPU_WDT_2047) | CPU_WDT_SEVERITY(5) },
	/* Core C6 for all three ACPI C-states */
	{ CSTATE_CONFIG_MSR, 0, CCR0_CC6EN | CCR1_CC6EN | CCR2_CC6EN },

	/* What CPUID reports: enhanced and fast short "rep movsb" */
	{ CPU_ID_FEATURES_7_MSR, 0, CPUID_7_ERMS },
	{ STRUCT_EXT_FEAT_ID_MSR, 0, FSRM },
	{ FEATURE_EXT_ID_MSR, UNKNOWN(22), 0 },
	{ FEATURE_EXT2_EAX_MSR, UNKNOWN(4), 0 },
	/* Let long string instructions bypass the cache. */
	{ MCODE_CTL_MSR, REP_STRING_ST_DIS, 0 },

	{ LS_CFG_MSR, TEMP_LOCK_CONT_THRESH(7), TEMP_LOCK_CONT_THRESH(1) |
	  ALLOW_NULL_SEL_BASE_LIMIT_UPD | SBEX_MISALIGNED_TLBMISS_MA1_FRC_MA2 },
	{ LS_CFG2_MSR, DIS_ST_PIPE_COMP_BYP | LIVE_LOCK_WIDGET_CNT_SEL(3) | DIS_FAST_TPR_OPT,
	  HW_PF_ST_PIPE_PRIO_SEL(3) },
	{ LS_CFG3_MSR, DIS_NC_FILLWITH_LTLI | UNKNOWN(56) | UNKNOWN(62),
	  DVM_SYNC_ONLY_ON_TLBI | DIS_MAB_FULL_SLEEP | EN_SPEC_ST_FILL |
	  DIS_SPEC_WC_NON_STRM_LD | UNKNOWN(57) | UNKNOWN(60) },
	{ DC_CFG2_MSR, DIS_DMB_STORE_LOCK, DIS_SCB_NTA_L1 },
	{ IC_CFG_MSR, UNKNOWN(8) | UNKNOWN(49) | UNKNOWN(50) | UNKNOWN(53),
	  UNKNOWN(7) | UNKNOWN(51) | UNKNOWN(52) },
	{ DE_CFG_MSR, 0, UNKNOWN(28) | UNKNOWN(32) | UNKNOWN(33) | UNKNOWN(48) },
	{ EX_CFG_MSR, 0, UNKNOWN(58) },
	{ BP_CFG_MSR, UNKNOWN(1) | UNKNOWN(2) | UNKNOWN(3) | UNKNOWN(4) | UNKNOWN(14),
	  UNKNOWN(5) | UNKNOWN(6) },

	{ L2_CFG_MSR, 0, EXPLICIT_TAG_L3_PROBE_LOOKUP | DIS_L2_PF_LOW_ARB_PRIORITY | DIS_HWA },
	{ CH_L2_CFG1_MSR, CBB_MASTER_EN, EN_MIB_THROTTLING | EN_MIB_TOKEN_DELAY |
	  EN_PROBE_INTERRUPT | EN_WCB_CONTEXT_DELAY },
	{ CH_L2_AA_CFG_MSR, 0, SCALE_REMOTE(SCALE_MUL4) | SCALE_MISS_L3_BW(SCALE_MUL4) |
	  SCALE_MISS_L3(SCALE_MUL4) | SCALE_DEMAND(SCALE_MUL4) },
	{ CH_L2_AA_PAIR_CFG0_MSR, 0, SUPPRESS_DIFF_VICT },
	{ CH_L2_AA_PAIR_CFG1_MSR, DEMAND_HIT_PF_RRIP(0xf) | NOT_UNUSED_PF_RRIP_LVL_B4_L1V(3),
	  NOT_UNUSED_PF_RRIP_LVL_B4_L1V(1) },
	{ CH_L3_CFG1_MSR, SDR_IF_WASTE_THRESH(7) | SDR_LS_WASTE_THRESH(7) | SDR_DYN_SUP_NEAR |
	  SDR_BURST_LIMIT(3) | SDR_IF_DIS | SDR_USE_L3_HIT_FOR_WASTED,
	  SDR_IF_WASTE_THRESH(5) | SDR_LS_WASTE_THRESH(5) | SDR_BURST_LIMIT(2) | SDR_IF_DIS },
	{ CH_L3_XI_CFG0_MSR, SDR_WASTE_THRESH(7),
	  SDR_SAMP_INTERVAL(3) | SDR_WASTE_THRESH(4) | SDR_HIT_SPEC_FEEDBACK_EN },
};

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
	vermeer_init_mca();

	/* Threads that share a register set the same bits, so they need no lock. */
	for (size_t i = 0; i < ARRAY_SIZE(core_settings); i++)
		msr_unset_and_set(core_settings[i].msr, core_settings[i].clear,
				  core_settings[i].set);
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
