/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * The board's start watch.
 *
 * An ITE IT5702 at SMBus address 0x68 (the controller behind the Q-Flash Plus button) watches
 * whether the BIOS comes up after a restart. Read from Gigabyte's F20c:
 *  - ResetSmi, which is also the ACPI reset register (port 0xb2, value 0xbe), writes 0x10 to its
 *    register 0x0f right before the reset.
 *  - DualBiosPlusIte5702Pei checks the signature behind command 0x10, sets register 0x0e to 1
 *    and 0x0d to 0x78, and writes 0x90 to register 0x0f.
 * Without that answer the board pulled the reset line about 20 seconds after the restart, in all
 * starts of coreboot on 2026-12-22 that did not answer. Do what the vendor module does, in the
 * same order and at the bus speed it uses (coreboot's own setup runs the bus at 400 kHz).
 */

#include <amdblocks/acpimmio.h>
#include <amdblocks/smbus.h>
#include <arch/io.h>
#include <console/console.h>
#include <delay.h>
#include <device/smbus_host.h>
#include <soc/iomap.h>
#include <timer.h>
#include <types.h>

#include "dual.h"

#define EC_ADDR			0x68
#define SMBTIMING_100KHZ	0xa0	/* hardware default */
#define BLOCK_BYTE_DONE		BIT(7)	/* in SMBHSTSTAT */
#define EC_WATCH_VALUE		0x0d
#define   EC_WATCH_VALUE_F20C	0x78
#define EC_WATCH_ENABLE		0x0e
#define EC_WATCH_CONTROL	0x0f
#define   EC_WATCH_ANSWER	0x90
#define EC_SIGNATURE		0x10
#define   EC_SIGNATURE_VALUE	0x5ac3a53c

static uintptr_t smbus(void)
{
	return (uintptr_t)acpimmio_smbus;
}

/*
 * SMBus block read, which the common driver does not offer. Returns the length or -1 - status.
 *
 * This one goes through the I/O ports, in the order of Gigabyte's SmBusPei. Through the memory
 * window the first data byte was lost on this board (a5 c3 5a 00 instead of 3c a5 c3 5a).
 */
static int block_read(uint8_t command, uint8_t *data, size_t size)
{
	struct stopwatch sw;
	uint8_t status;

	outb(BLOCK_BYTE_DONE, SMB_BASE_ADDR + SMBHSTSTAT);
	outb(SMBHST_STAT_VAL_BITS, SMB_BASE_ADDR + SMBHSTSTAT);
	outb(EC_ADDR << 1 | 1, SMB_BASE_ADDR + SMBHSTADDR);
	outb(command, SMB_BASE_ADDR + SMBHSTCMD);
	outb(size, SMB_BASE_ADDR + SMBHSTDAT0);
	inb(SMB_BASE_ADDR + SMBHSTCTRL);	/* resets the index of the block buffer */
	outb(SMBHST_CTRL_BLK_RW | SMBHST_CTRL_STRT, SMB_BASE_ADDR + SMBHSTCTRL);

	stopwatch_init_msecs_expire(&sw, 50);
	do {
		status = inb(SMB_BASE_ADDR + SMBHSTSTAT) & SMBHST_STAT_VAL_BITS;
		if (status & SMBHST_STAT_ERROR_BITS || stopwatch_expired(&sw)) {
			outb(SMBHST_STAT_VAL_BITS, SMB_BASE_ADDR + SMBHSTSTAT);
			return -1 - status;
		}
	} while (status != SMBHST_STAT_INTERRUPT);

	const size_t length = inb(SMB_BASE_ADDR + SMBHSTDAT0);

	for (size_t i = 0; i < length && i < size; i++) {
		data[i] = inb(SMB_BASE_ADDR + SMBHSTBLKDAT);
		outb(BLOCK_BYTE_DONE, SMB_BASE_ADDR + SMBHSTSTAT);
	}
	outb(SMBHST_STAT_VAL_BITS, SMB_BASE_ADDR + SMBHSTSTAT);
	return length;
}

/* The signature, or its last three bytes when the first one got lost on the way. */
static bool is_controller(uint32_t signature)
{
	return signature == EC_SIGNATURE_VALUE ||
	       (signature & 0xffffff) == EC_SIGNATURE_VALUE >> 8;
}

static int read_register(uint8_t reg)
{
	mdelay(10);	/* as F20c does before every access */
	return do_smbus_read_byte(smbus(), EC_ADDR, reg);
}

static int write_register(uint8_t reg, uint8_t value)
{
	mdelay(10);
	return do_smbus_write_byte(smbus(), EC_ADDR, reg, value);
}

static void answer(void)
{
	uint8_t id[4] = { 0 };
	uint32_t signature = 0;
	int length = -1;

	for (int tries = 0; tries < 3 && !is_controller(signature); tries++) {
		mdelay(10);
		length = block_read(EC_SIGNATURE, id, sizeof(id));
		signature = id[0] | id[1] << 8 | id[2] << 16 | (uint32_t)id[3] << 24;
	}
	if (!is_controller(signature)) {
		printk(BIOS_WARNING, "Start watch: no controller (length %d, signature %08x)\n",
		       length, signature);
		return;
	}

	const int enable = read_register(EC_WATCH_ENABLE);
	int done = 0;

	if (enable >= 0 && enable != 1)
		done |= write_register(EC_WATCH_ENABLE, 1);

	const int value = read_register(EC_WATCH_VALUE);

	if (value >= 0 && value != EC_WATCH_VALUE_F20C)
		done |= write_register(EC_WATCH_VALUE, EC_WATCH_VALUE_F20C);

	const int control = read_register(EC_WATCH_CONTROL);

	done |= write_register(EC_WATCH_CONTROL, EC_WATCH_ANSWER);
	printk(done ? BIOS_ERR : BIOS_INFO,
	       "Start watch: signature %08x, 0d-0f were %02x %02x %02x, answer %s, 0f now %02x\n",
	       signature, value & 0xff, enable & 0xff, control & 0xff, done ? "FAILED" : "sent",
	       read_register(EC_WATCH_CONTROL) & 0xff);
}

void start_watch_answer(void)
{
	const uint8_t timing = smbus_read8(SMBTIMING);

	smbus_write8(SMBTIMING, SMBTIMING_100KHZ);
	answer();
	smbus_write8(SMBTIMING, timing);
}
