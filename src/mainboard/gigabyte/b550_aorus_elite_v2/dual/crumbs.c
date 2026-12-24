/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * How far a start got, in CMOS bank 1. The vendor firmware leaves these bytes alone, so they can
 * be read after a failed start (tools/read_crumbs.py):
 *   0xe8     how far the boot got, one bit per enum milestone 0-7
 *   0xe9     what was found, bits 8-11
 *   0xea     CPU threads that answered
 *   0xeb     magic 0xb5
 *   0xec-ed  the ramstage's console lines that the full flash log did not take, then the marks of
 *            the UEFI payload
 *   0xf2     magic 0xcb
 *   0xf3     next slot (0-11)
 *   0xf4-ff  the last 12 POST codes
 *
 * Used by others: 0x04-0x07 and 0x0d AMD's memory training (ram.c), 0xe3-0xe7 the boot switch in
 * the vendor firmware, 0xee-0xef payload choice (payload.c).
 */

#include <arch/io.h>
#include <bootstate.h>
#include <console/console.h>
#include <cpu/x86/mp.h>
#include <device/device.h>
#include <smp/atomic.h>
#include <static.h>
#include <types.h>

#include "dual.h"

#define MILESTONES		0xe8
#define THREADS			0xea
#define MILESTONES_MAGIC	0xeb
#define  MILESTONES_VALID	0xb5
#define UNLOGGED_LINES		0xec

#define CODES_MAGIC		0xf2
#define  CODES_VALID		0xcb
#define CODES_NEXT		0xf3
#define CODES			0xf4
#define  NUM_CODES		12

#define POSTCODE_FIRST_C	0xb1

static uint8_t previous_codes[NUM_CODES];
static uint8_t previous_milestones[3];
static bool have_previous_codes, have_previous_milestones;

/* Port 0x72 takes the full index, port 0x70 reaches bank 0 only. */
uint8_t cmos_bank1_read(uint8_t idx)
{
	outb(idx, 0x72);
	return inb(0x73);
}

void cmos_bank1_write(uint8_t idx, uint8_t value)
{
	outb(idx, 0x72);
	outb(value, 0x73);
}

void set_milestone(enum milestone milestone)
{
	const uint8_t idx = MILESTONES + milestone / 8;

	cmos_bank1_write(idx, cmos_bank1_read(idx) | 1 << (milestone % 8));
}

static void write_unlogged_lines(uint16_t lines)
{
	cmos_bank1_write(UNLOGGED_LINES, lines & 0xff);
	cmos_bank1_write(UNLOGGED_LINES + 1, lines >> 8);
}

void count_unlogged_line(void)
{
	static uint16_t lines;

	if (ENV_RAMSTAGE)
		write_unlogged_lines(++lines);
}

void print_previous_post_codes(void)
{
	if (have_previous_milestones)
		printk(BIOS_INFO, "Previous boot: progress %02x, found %02x, %u CPU threads\n",
		       previous_milestones[0], previous_milestones[1], previous_milestones[2]);
	if (!have_previous_codes)
		return;
	printk(BIOS_INFO, "Previous POST codes (oldest first):");
	for (size_t i = 0; i < NUM_CODES; i++)
		printk(BIOS_INFO, " %02x", previous_codes[i]);
	printk(BIOS_INFO, "\n");
}

static void start_new_record(void)
{
	const uint8_t next = cmos_bank1_read(CODES_NEXT);

	have_previous_codes = cmos_bank1_read(CODES_MAGIC) == CODES_VALID && next < NUM_CODES;
	have_previous_milestones = cmos_bank1_read(MILESTONES_MAGIC) == MILESTONES_VALID;

	for (size_t i = 0; i < NUM_CODES; i++)
		previous_codes[i] = cmos_bank1_read(CODES + (next + i) % NUM_CODES);
	for (size_t i = 0; i < NUM_CODES; i++)
		cmos_bank1_write(CODES + i, 0);
	cmos_bank1_write(CODES_NEXT, 0);
	cmos_bank1_write(CODES_MAGIC, CODES_VALID);

	for (size_t i = 0; i < ARRAY_SIZE(previous_milestones); i++) {
		previous_milestones[i] = cmos_bank1_read(MILESTONES + i);
		cmos_bank1_write(MILESTONES + i, 0);
	}
	write_unlogged_lines(0);
	cmos_bank1_write(MILESTONES_MAGIC, MILESTONES_VALID);
}

void mainboard_post(uint8_t value)
{
	static bool stage_marked;

	if (ENV_SMM)
		return;

	if (ENV_BOOTBLOCK && value == POSTCODE_FIRST_C)
		start_new_record();
	if (!stage_marked)
		set_milestone(ENV_RAMSTAGE ? MS_RAMSTAGE :
			      ENV_BOOTBLOCK ? MS_BOOTBLOCK : MS_ROMSTAGE);
	stage_marked = true;

	const uint8_t next = cmos_bank1_read(CODES_NEXT) % NUM_CODES;

	cmos_bank1_write(CODES + next, value);
	cmos_bank1_write(CODES_NEXT, (next + 1) % NUM_CODES);
}

#if ENV_RAMSTAGE
static atomic_t threads;

static void count_thread(void *unused)
{
	atomic_inc(&threads);
}

static void mark_device_behind(const struct device *bridge, enum milestone milestone)
{
	if (!is_dev_enabled(bridge) || !bridge->downstream)
		return;
	for (const struct device *dev = bridge->downstream->children; dev; dev = dev->sibling)
		if (dev->enabled)
			set_milestone(milestone);
}

static void record_devices(void *unused)
{
	set_milestone(MS_DEVICES_READY);
	mark_device_behind(DEV_PTR(gpp_bridge_3_1), MS_SLOT_DEVICE);
	mark_device_behind(DEV_PTR(gpp_bridge_1_1), MS_M2_DEVICE);
	mark_device_behind(DEV_PTR(gpp_bridge_1_2), MS_CHIPSET_DEVICE);

	if (mp_run_on_all_cpus_synchronously(count_thread, NULL) != CB_SUCCESS)
		printk(BIOS_ERR, "Not every CPU thread answered\n");
	cmos_bank1_write(THREADS, atomic_read(&threads));
	printk(BIOS_INFO, "%d CPU threads answered\n", atomic_read(&threads));
}

static void mark(void *milestone)
{
	/* The UEFI payload keeps its own marks there. */
	if ((uintptr_t)milestone == MS_PAYLOAD_START)
		write_unlogged_lines(0);
	set_milestone((uintptr_t)milestone);
}

BOOT_STATE_INIT_ENTRY(BS_DEV_ENUMERATE, BS_ON_EXIT, mark, (void *)MS_PCI_ENUMERATED);
BOOT_STATE_INIT_ENTRY(BS_DEV_INIT, BS_ON_EXIT, record_devices, NULL);
BOOT_STATE_INIT_ENTRY(BS_WRITE_TABLES, BS_ON_EXIT, mark, (void *)MS_TABLES_WRITTEN);
BOOT_STATE_INIT_ENTRY(BS_PAYLOAD_LOAD, BS_ON_EXIT, mark, (void *)MS_PAYLOAD_LOADED);
BOOT_STATE_INIT_ENTRY(BS_PAYLOAD_BOOT, BS_ON_ENTRY, mark, (void *)MS_PAYLOAD_START);
#endif
