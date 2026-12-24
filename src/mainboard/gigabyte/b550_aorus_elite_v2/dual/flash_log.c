/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * Console in the lower bank of the 32 MiB flash, which this CPU never uses.
 *
 * The generic flash console uses three-byte addresses and the FMAP of the upper bank. This one
 * only sends commands with four-byte addresses, so it neither depends on nor changes the
 * chip's address mode. It only programs erased bytes and never erases.
 */

#include <commonlib/helpers.h>
#include <console/console.h>
#include <console/flash.h>
#include <spi-generic.h>
#include <timer.h>
#include <types.h>

#include "dual.h"

#define LOG_START	0xa10000
#define LOG_END		(LOG_START + CONFIG_CONSOLE_SPI_FLASH_BUFFER_SIZE)

#define CMD_WREN	0x06
#define CMD_RDSR	0x05
#define CMD_READ4B	0x13
#define CMD_PP4B	0x12
#define SR_WIP		BIT(0)
#define SR_WEL		BIT(1)
#define PAGE		256
#define CHUNK		64	/* The controller FIFO also holds the address. */

static struct spi_slave slave;
static uint32_t log_pos;
static uint8_t line[CHUNK];
static size_t line_len;
static bool ready, busy;

static int xfer(const void *tx, size_t tx_len, void *rx, size_t rx_len)
{
	struct spi_op ops[] = {
		{ .dout = tx, .bytesout = tx_len },
		{ .din = rx, .bytesin = rx_len },
	};

	return spi_xfer_vector(&slave, ops, rx_len ? 2 : 1);
}

static void command4(uint8_t *cmd, uint8_t opcode, uint32_t addr)
{
	cmd[0] = opcode;
	cmd[1] = addr >> 24;
	cmd[2] = addr >> 16;
	cmd[3] = addr >> 8;
	cmd[4] = addr;
}

static bool wait_status(uint8_t mask, uint8_t value)
{
	const uint8_t cmd = CMD_RDSR;
	struct stopwatch sw;
	uint8_t status;

	stopwatch_init_msecs_expire(&sw, 20);
	do {
		if (xfer(&cmd, 1, &status, 1))
			return false;
		if ((status & mask) == value)
			return true;
	} while (!stopwatch_expired(&sw));
	return false;
}

static bool program(uint32_t addr, const uint8_t *data, size_t len)
{
	const uint8_t wren = CMD_WREN;
	uint8_t cmd[5 + CHUNK];

	/* Outside the log region nothing may ever be written. */
	if (!len || len > CHUNK || addr < LOG_START || addr + len > LOG_END ||
	    addr / PAGE != (addr + len - 1) / PAGE)
		return false;
	if (!wait_status(SR_WIP, 0) || xfer(&wren, 1, NULL, 0) ||
	    !wait_status(SR_WIP | SR_WEL, SR_WEL))
		return false;
	command4(cmd, CMD_PP4B, addr);
	for (size_t i = 0; i < len; i++)
		cmd[5 + i] = data[i];
	return !xfer(cmd, 5 + len, NULL, 0) && wait_status(SR_WIP, 0);
}

void flashconsole_init(void)
{
	uint8_t cmd[5], data[CHUNK];

	ready = false;
	line_len = 0;
	if (spi_setup_slave(CONFIG_BOOT_DEVICE_SPI_FLASH_BUS, 0, &slave))
		return;

	/*
	 * Continue at the first completely erased chunk. The log has no gaps, so halve the range
	 * instead of reading all of it, which takes 0.7 s.
	 */
	uint32_t low = 0, high = (LOG_END - LOG_START) / CHUNK;
	while (low < high) {
		const uint32_t mid = (low + high) / 2;
		size_t blank = 0;
		command4(cmd, CMD_READ4B, LOG_START + mid * CHUNK);
		if (xfer(cmd, sizeof(cmd), data, sizeof(data)))
			return;
		while (blank < CHUNK && data[blank] == 0xff)
			blank++;
		if (blank == CHUNK)
			high = mid;
		else
			low = mid + 1;
	}
	log_pos = LOG_START + low * CHUNK;
	ready = log_pos < LOG_END;
}

void flashconsole_tx_flush(void)
{
	/* The SPI driver may print on errors. */
	if (busy || !ready || !line_len)
		return;
	busy = true;
	const size_t len = MIN(line_len, PAGE - log_pos % PAGE);
	ready = program(log_pos, line, len);
	log_pos += len;
	for (size_t i = len; i < line_len; i++)
		line[i - len] = line[i];
	line_len -= len;
	ready = ready && log_pos < LOG_END;
	busy = false;
	if (line_len)
		flashconsole_tx_flush();
}

void flashconsole_tx_byte(unsigned char c)
{
	if (!ready && !busy && c == '\n')
		count_unlogged_line();	/* shows where a start stops */
	if (!ready || busy || c == 0xff)
		return;
	line[line_len++] = c;
	if (line_len == CHUNK || c == '\n')
		flashconsole_tx_flush();
}
