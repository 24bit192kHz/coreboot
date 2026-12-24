/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef AMD_VERMEER_CORE_MSR_H
#define AMD_VERMEER_CORE_MSR_H

#include <types.h>

/*
 * Registers of a Zen 3 core that AMD's public manuals leave out. The names are those of the
 * illumos kernel (usr/src/uts/intel/sys/amdzen/ccx.h in oxidecomputer/illumos-gate), those of
 * the MCA masks come from AMD's openSIL. Neither has names for the bits that are UNKNOWN here.
 */
#define FIELD(value, shift)		((uint64_t)(value) << (shift))
#define UNKNOWN(bit)			FIELD(1, bit)

/* HWCR_MSR */
#define  EFF_FREQ_READ_ONLY_LOCK	FIELD(1, 27)

#define CPU_WATCHDOG_MSR		0xc0010074
#define  CPU_WDT_EN			FIELD(1, 0)
#define  CPU_WDT_COUNT_SEL(n)		FIELD(n, 3)
#define   CPU_WDT_2047			1	/* times 1.31 ms */
#define  CPU_WDT_SEVERITY(n)		FIELD(n, 7)
#define  CPU_WDT_MASK			0x3ff

#define CSTATE_CONFIG_MSR		0xc0010296
#define  CCR0_CC6EN			FIELD(1, 6)
#define  CCR1_CC6EN			FIELD(1, 14)
#define  CCR2_CC6EN			FIELD(1, 22)

#define MCODE_CTL_MSR			0xc0011000
#define  REP_STRING_ST_DIS		FIELD(1, 15)

/* CPU_ID_FEATURES_7_MSR */
#define  CPUID_7_ERMS			FIELD(1, 9)

/* LS_CFG_MSR */
#define  SBEX_MISALIGNED_TLBMISS_MA1_FRC_MA2	FIELD(1, 43)
#define  ALLOW_NULL_SEL_BASE_LIMIT_UPD	FIELD(1, 46)
#define  TEMP_LOCK_CONT_THRESH(n)	FIELD(n, 50)

#define L2_CFG_MSR			0xc001102a
#define  EXPLICIT_TAG_L3_PROBE_LOOKUP	FIELD(1, 7)
#define  DIS_L2_PF_LOW_ARB_PRIORITY	FIELD(1, 15)
#define  DIS_HWA			FIELD(1, 16)

/* LS_CFG2_MSR */
#define  HW_PF_ST_PIPE_PRIO_SEL(n)	FIELD(n, 35)
#define  DIS_FAST_TPR_OPT		FIELD(1, 47)
#define  LIVE_LOCK_WIDGET_CNT_SEL(n)	FIELD(n, 51)
#define  DIS_ST_PIPE_COMP_BYP		FIELD(1, 57)

#define BP_CFG_MSR			0xc001102e

#define CH_L3_CFG1_MSR			0xc0011093
#define  SDR_IF_WASTE_THRESH(n)		FIELD(n, 7)
#define  SDR_LS_WASTE_THRESH(n)		FIELD(n, 10)
#define  SDR_DYN_SUP_NEAR		FIELD(1, 18)
#define  SDR_BURST_LIMIT(n)		FIELD(n, 19)
#define  SDR_IF_DIS			FIELD(1, 22)
#define  SDR_USE_L3_HIT_FOR_WASTED	FIELD(1, 23)

#define CH_L3_XI_CFG0_MSR		0xc0011097
#define  SDR_SAMP_INTERVAL(n)		FIELD(n, 1)
#define  SDR_WASTE_THRESH(n)		FIELD(n, 6)
#define  SDR_HIT_SPEC_FEEDBACK_EN	FIELD(1, 12)

#define FEATURE_EXT_ID_MSR		0xc00110dc
#define FEATURE_EXT2_EAX_MSR		0xc00110de

#define STRUCT_EXT_FEAT_ID_MSR		0xc00110df
#define  FSRM				FIELD(1, 36)

#define CH_L2_CFG1_MSR			0xc00110e2
#define  EN_MIB_THROTTLING		FIELD(1, 3)
#define  EN_MIB_TOKEN_DELAY		FIELD(1, 4)
#define  EN_PROBE_INTERRUPT		FIELD(1, 19)
#define  CBB_MASTER_EN			FIELD(1, 32)
#define  EN_WCB_CONTEXT_DELAY		FIELD(1, 49)

#define LS_CFG3_MSR			0xc00110e5
#define  DVM_SYNC_ONLY_ON_TLBI		FIELD(1, 8)
#define  DIS_MAB_FULL_SLEEP		FIELD(1, 13)
#define  EN_SPEC_ST_FILL		FIELD(1, 26)
#define  DIS_SPEC_WC_NON_STRM_LD	FIELD(1, 30)
#define  DIS_NC_FILLWITH_LTLI		FIELD(1, 42)

#define DC_CFG2_MSR			0xc00110e7
#define  DIS_DMB_STORE_LOCK		FIELD(1, 3)
#define  DIS_SCB_NTA_L1			FIELD(1, 7)

#define CH_L2_AA_CFG_MSR		0xc00110e8
#define  SCALE_REMOTE(n)		FIELD(n, 4)
#define  SCALE_MISS_L3_BW(n)		FIELD(n, 6)
#define  SCALE_MISS_L3(n)		FIELD(n, 8)
#define  SCALE_DEMAND(n)		FIELD(n, 10)
#define   SCALE_MUL4			3

#define CH_L2_AA_PAIR_CFG0_MSR		0xc00110e9
#define  SUPPRESS_DIFF_VICT		FIELD(1, 24)

#define CH_L2_AA_PAIR_CFG1_MSR		0xc00110ea
#define  DEMAND_HIT_PF_RRIP(n)		FIELD(n, 4)
#define  NOT_UNUSED_PF_RRIP_LVL_B4_L1V(n)	FIELD(n, 22)

#endif /* AMD_VERMEER_CORE_MSR_H */
