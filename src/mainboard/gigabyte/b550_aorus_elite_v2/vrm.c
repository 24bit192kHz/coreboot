/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * Renesas RAA229004, the controller of the CPU and SoC voltages. It forgets these settings when
 * the power goes off, so they must be there before the CPU leaves its reset clock.
 */

#include <bootstate.h>
#include <console/console.h>
#include <delay.h>
#include <device/i2c_simple.h>
#include <gpio.h>
#include <types.h>

#define VRM_BUS				2
#define VRM_ADDRESS			0x60

#define PMBUS_PAGE			0x00
#define  PAGE_CPU			0
#define  PAGE_SOC			1
#define PMBUS_VOUT_CAL_OFFSET		0x23
#define PMBUS_VOUT_DROOP		0x28
/* The vendor's "Standard" load lines for CPUs with 12 and 16 cores */
#define  CPU_LOAD_LINE			0x4e
#define  SOC_LOAD_LINE			0x7e
#define PMBUS_REVISION			0x98
#define  PMBUS_REVISION_1_3		0x33
#define RENESAS_DATA			0xc5
#define RENESAS_ADDRESS			0xc7
#define RENESAS_MODE			0xf0
#define  VOLTAGE_FROM_PMBUS		0x0030	/* instead of from the CPU */

/* The vendor firmware's values for registers that have no public description */
static const struct {
	uint16_t address;
	uint32_t value;
} renesas_registers[] = {
	{ 0xe0dd, 0xd9070784 },
	{ 0xe992, 0x00000000 },
	{ 0xe993, 0x00000000 },
	{ 0xea0b, 0xd0000008 },
	{ 0x00ea, 0xd0000008 },
};

static int write_word(uint8_t command, uint16_t value)
{
	uint8_t data[] = { command, value, value >> 8 };

	return i2c_write_raw(VRM_BUS, VRM_ADDRESS, data, sizeof(data));
}

static int select_page(uint8_t page)
{
	return i2c_writeb(VRM_BUS, VRM_ADDRESS, PMBUS_PAGE, page);
}

static int let_cpu_control_voltage(uint8_t page)
{
	uint8_t mode[2];

	if (select_page(page) ||
	    i2c_read_bytes(VRM_BUS, VRM_ADDRESS, RENESAS_MODE, mode, sizeof(mode)))
		return -1;

	return write_word(RENESAS_MODE, (mode[1] << 8 | mode[0]) & ~VOLTAGE_FROM_PMBUS) ||
	       write_word(PMBUS_VOUT_CAL_OFFSET, 0);
}

static int write_renesas_register(uint16_t address, uint32_t value)
{
	uint8_t data[] = { RENESAS_DATA, value, value >> 8, value >> 16, value >> 24 };

	if (write_word(RENESAS_ADDRESS, address))
		return -1;
	udelay(100);
	if (i2c_write_raw(VRM_BUS, VRM_ADDRESS, data, sizeof(data)))
		return -1;
	udelay(100);
	return 0;
}

static int set_up_controller(void)
{
	uint8_t revision;

	if (i2c_readb(VRM_BUS, VRM_ADDRESS, PMBUS_REVISION, &revision) ||
	    revision != PMBUS_REVISION_1_3)
		return -1;

	if (let_cpu_control_voltage(PAGE_SOC) || let_cpu_control_voltage(PAGE_CPU))
		return -1;

	for (size_t i = 0; i < ARRAY_SIZE(renesas_registers); i++) {
		if (write_renesas_register(renesas_registers[i].address,
					   renesas_registers[i].value))
			return -1;
	}

	return write_word(PMBUS_VOUT_DROOP, CPU_LOAD_LINE) || select_page(PAGE_SOC) ||
	       write_word(PMBUS_VOUT_DROOP, SOC_LOAD_LINE) || select_page(PAGE_CPU);
}

static void init_vrm(void *unused)
{
	/* The SMBus and this I2C controller share the pins. */
	static const struct soc_amd_gpio i2c_pads[] = {
		PAD_NF(GPIO_113, I2C2_SCL, PULL_NONE),
		PAD_NF(GPIO_114, I2C2_SDA, PULL_NONE),
	};
	static const struct soc_amd_gpio smbus_pads[] = {
		PAD_NF(GPIO_113, SCL0, PULL_NONE),
		PAD_NF(GPIO_114, SDA0, PULL_NONE),
	};

	gpio_configure_pads(i2c_pads, ARRAY_SIZE(i2c_pads));
	if (set_up_controller()) {
		printk(BIOS_ERR, "Can't set up the voltage controller\n");
		select_page(PAGE_CPU);
	}
	gpio_configure_pads(smbus_pads, ARRAY_SIZE(smbus_pads));
}

BOOT_STATE_INIT_ENTRY(BS_DEV_INIT_CHIPS, BS_ON_EXIT, init_vrm, NULL);
