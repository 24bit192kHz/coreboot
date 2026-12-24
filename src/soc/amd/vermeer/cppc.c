/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * These CPUs have no MSRs for CPPC. The OS exchanges its requests with the SMU through shared
 * memory and a doorbell, a Platform Communications Channel (PCC).
 */

#include <acpi/acpi.h>
#include <acpi/acpi_pcct.h>
#include <acpi/acpigen.h>
#include <amdblocks/cppc.h>
#include <amdblocks/smu.h>
#include <cbmem.h>
#include <console/console.h>
#include <cpu/amd/msr.h>
#include <cpu/x86/cache.h>
#include <soc/cpu.h>
#include <soc/nbio.h>
#include <soc/smu.h>
#include <string.h>
#include <types.h>

#define PCC_SIZE		(64 * KiB)
#define PCC_SIGNATURE		0x50434300	/* "PCC", subspace 0 */
#define PCC_CPU_REGS_SIZE	0x100
#define PCC_DOORBELL		(SMU_MMIO_BASE + 0x10540)

static uint32_t *shared_memory;
static uint32_t nominal_mhz, lowest_mhz;

static enum cb_err get_frequency(enum smu_message_id id, uint32_t *mhz)
{
	struct smu_payload payload = { 0 };
	const enum cb_err ret = send_smu_message(id, &payload);

	*mhz = payload.msg[0];
	return ret;
}

void vermeer_init_cppc(void)
{
	/* The SMU needs it aligned to its size. */
	void *memory = cbmem_add(CBMEM_ID_AMD_CPPC, 2 * PCC_SIZE);

	if (!memory)
		return;
	memory = (void *)ALIGN_UP((uintptr_t)memory, PCC_SIZE);
	memset(memory, 0, PCC_SIZE);
	*(uint32_t *)memory = PCC_SIGNATURE;
	wbinvd();

	struct smu_payload address = { .msg = { (uintptr_t)memory } };

	if (get_frequency(SMC_MSG_GET_NOMINAL_FREQ, &nominal_mhz) ||
	    get_frequency(SMC_MSG_GET_LOWEST_FREQ, &lowest_mhz) ||
	    send_smu_message(SMC_MSG_SET_CPPC_ADDRESS, &address))
		printk(BIOS_ERR, "The SMU doesn't offer CPPC\n");
	else
		shared_memory = memory;
}

uintptr_t acpi_soc_fill_pcct(struct acpi_pcct *pcct, uintptr_t current)
{
	struct acpi_pcct_generic *subspace = (void *)current;

	if (!shared_memory)
		return 0;

	*subspace = (struct acpi_pcct_generic) {
		.type = PCCT_TYPE_GENERIC,
		.length = sizeof(*subspace),
		.base_address = (uintptr_t)shared_memory,
		.length_of_range = PCC_SIZE,
		.doorbell_register = {
			.space_id = ACPI_ADDRESS_SPACE_MEMORY,
			.bit_width = 64,
			.access_size = ACPI_ACCESS_SIZE_QWORD_ACCESS,
			.addrl = PCC_DOORBELL,
		},
		.doorbell_preserve = 0xffffffff00000000ULL,
		.doorbell_write = 1,
		/* As in the vendor's table */
		.nominal_latency = 4000,		/* us */
		.max_periodic_access_rate = 60000,	/* per minute */
	};

	return current + sizeof(*subspace);
}

/* The SMU orders the CPUs by their APIC ID. */
static size_t get_cpu_slot(unsigned int uid)
{
	uint32_t apic_ids[CONFIG_MAX_CPUS];
	const size_t count = acpi_get_cpu_apic_ids(apic_ids, ARRAY_SIZE(apic_ids));
	size_t slot = 0;

	for (size_t i = 0; i < count; i++)
		slot += apic_ids[i] < apic_ids[uid];
	return slot;
}

#define PCC_REG(offset) CPPC_REG(((acpi_addr_t) { \
		.space_id = ACPI_ADDRESS_SPACE_PCC, \
		.bit_width = 32, \
		.addrl = base + (offset), \
	}))

void generate_cppc_entries(unsigned int uid)
{
	const size_t base = get_cpu_slot(uid) * PCC_CPU_REGS_SIZE;

	if (!shared_memory)
		return;

	acpigen_write_CPPC_package(&(struct cppc_config) {
		.version = CPPC_VERSION_3,
		.entries = {
			[CPPC_HIGHEST_PERF] = PCC_REG(0x00),
			[CPPC_NOMINAL_PERF] = PCC_REG(0x04),
			[CPPC_LOWEST_NONL_PERF] = PCC_REG(0x08),
			[CPPC_LOWEST_PERF] = PCC_REG(0x0c),
			[CPPC_DESIRED_PERF] = PCC_REG(0x14),
			[CPPC_MIN_PERF] = PCC_REG(0x18),
			[CPPC_MAX_PERF] = PCC_REG(0x1c),
			[CPPC_REF_PERF_COUNTER] =
				CPPC_REG_MSR(MSR_MAX_PERFORMANCE_FREQUENCY_CLOCK_COUNT, 0, 64),
			[CPPC_DELIVERED_PERF_COUNTER] =
				CPPC_REG_MSR(MSR_ACTUAL_PERFORMANCE_FREQUENCY_CLOCK_COUNT, 0, 64),
			[CPPC_PERF_LIMITED] = PCC_REG(0x40),
			[CPPC_ENABLE] = PCC_REG(0x44),
			[CPPC_AUTO_SELECT] = PCC_REG(0x48),
			[CPPC_PERF_PREF] = PCC_REG(0x50),
			[CPPC_LOWEST_FREQ] = CPPC_DWORD(lowest_mhz),
			[CPPC_NOMINAL_FREQ] = CPPC_DWORD(nominal_mhz),
		},
	});

	acpigen_write_method("_CPC", 0);
	acpigen_emit_byte(RETURN_OP);
	acpigen_emit_namestring(CPPC_PACKAGE_NAME);
	acpigen_pop_len();
}
