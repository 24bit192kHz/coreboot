/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * Power limits and Curve Optimizer offsets of the author's 5950X, found by long tests. Offsets
 * that one CPU takes can crash another one of the same model.
 */

#include <amdblocks/smn.h>
#include <amdblocks/smu.h>
#include <bootstate.h>
#include <console/console.h>
#include <timer.h>
#include <types.h>

#define SMC_MSG_SET_CURVE_OFFSET	0x35
#define SMC_MSG_GET_CURVE_OFFSET	0x48

/* The second mailbox of the SMU, addresses as in the ryzen_smu Linux driver */
#define SMN_RSMU_MESSAGE		0x3b10524
#define SMN_RSMU_RESPONSE		0x3b10570
#define SMN_RSMU_ARGUMENTS		0x3b10a40
#define RSMU_SET_PPT			0x53
#define RSMU_SET_TDC			0x54
#define RSMU_SET_EDC			0x55

#define CORES				16
#define CORE_ADDRESS(core)		((core) / 8 << 28 | (core) % 8 << 20)

static bool rsmu(uint32_t message, uint32_t argument)
{
	if (!wait_ms(1000, smn_read32(SMN_RSMU_RESPONSE)))
		return false;

	smn_write32(SMN_RSMU_RESPONSE, 0);
	smn_write32(SMN_RSMU_ARGUMENTS, argument);
	for (unsigned int i = 1; i < SMU_NUM_ARGS; i++)
		smn_write32(SMN_RSMU_ARGUMENTS + 4 * i, 0);
	smn_write32(SMN_RSMU_MESSAGE, message);

	return wait_ms(1000, smn_read32(SMN_RSMU_RESPONSE)) &&
	       smn_read32(SMN_RSMU_RESPONSE) == 1;
}

static bool set_curve_offset(unsigned int core, int offset)
{
	struct smu_payload set = { .msg = { CORE_ADDRESS(core) | (offset & 0xffff) } };
	struct smu_payload get = { .msg = { CORE_ADDRESS(core) } };

	return send_smu_message(SMC_MSG_SET_CURVE_OFFSET, &set) == CB_SUCCESS &&
	       send_smu_message(SMC_MSG_GET_CURVE_OFFSET, &get) == CB_SUCCESS &&
	       (int16_t)get.msg[0] == offset;
}

static void tune_cpu(void *unused)
{
	/* In mW and mA */
	bool good = rsmu(RSMU_SET_PPT, 720 * 1000) && rsmu(RSMU_SET_TDC, 420 * 1000) &&
		    rsmu(RSMU_SET_EDC, 215 * 1000);

	for (unsigned int core = 0; core < CORES; core++)
		good &= set_curve_offset(core, core ? -25 : -15);

	printk(good ? BIOS_INFO : BIOS_ERR, "CPU tuning %s\n", good ? "active" : "failed");
}

BOOT_STATE_INIT_ENTRY(BS_POST_DEVICE, BS_ON_EXIT, tune_cpu, NULL);
