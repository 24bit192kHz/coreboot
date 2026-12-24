/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/msr_zen.h>
#include <cpu/x86/msr.h>
#include <soc/cpu.h>
#include <types.h>

/* MCAX_CONFIG_MSR */
#define TRANSPARENT_ERRORS_SUPPORTED	BIT(1)
#define DEFERRED_ERRORS_SUPPORTED	BIT(2)
#define LOG_TRANSPARENT_ERRORS		(1ULL << 33)
#define LOG_DEFERRED_ERRORS_IN_STATUS	(1ULL << 34)

/* Upper half of MCAX_IPID_MSR: the unit that a bank belongs to */
#define UNIT(hardware_id, type)		((type) << 16 | (hardware_id))
#define UNIT_LS				UNIT(0xb0, 0x10)
#define UNIT_L2				UNIT(0xb0, 2)
#define UNIT_FP				UNIT(0xb0, 6)
#define UNIT_L3				UNIT(0xb0, 7)
#define UNIT_COHERENT_SLAVE		UNIT(0x2e, 2)
#define UNIT_NBIO			UNIT(0x18, 0)

/* The bits have the names from AMD's public manuals. */
static const struct {
	uint32_t unit;
	uint32_t errors;
} masked_errors[] = {
	{ UNIT_LS, BIT(19) | BIT(20) | BIT(21) },	/* SystemReadDataError Load, Scb, Wcb */
	{ UNIT_L2, BIT(3) },				/* Hwa */
	{ UNIT_FP, BIT(6) },				/* HWA */
	{ UNIT_L3, BIT(7) },				/* Hwa */
	{ UNIT_COHERENT_SLAVE, BIT(1) },		/* FTI_ADDR_VIOL */
	/* Without this, the OS reports a corrected PCIe error in every start. */
	{ UNIT_NBIO, BIT(1) | BIT(2) },			/* PCIE_Sideband, ErrEvent */
};

/* A thread reads zero from the banks that belong to another one. */
void vermeer_init_mca(void)
{
	const unsigned int banks = mca_get_bank_count();

	for (unsigned int bank = 0; bank < banks; bank++) {
		const uint32_t unit = rdmsr(MCAX_IPID_MSR(bank)).hi;
		const uint32_t config = rdmsr(MCAX_CONFIG_MSR(bank)).lo;

		if (config & TRANSPARENT_ERRORS_SUPPORTED)
			msr_unset(MCAX_CONFIG_MSR(bank), LOG_TRANSPARENT_ERRORS);
		if (config & DEFERRED_ERRORS_SUPPORTED)
			msr_set(MCAX_CONFIG_MSR(bank), LOG_DEFERRED_ERRORS_IN_STATUS);

		for (size_t i = 0; i < ARRAY_SIZE(masked_errors); i++)
			if (masked_errors[i].unit == unit)
				wrmsr(MCA_CTL_MASK_MSR(bank),
				      (msr_t){ .lo = masked_errors[i].errors });
	}
}
