/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * A water pump cools the author's CPU, at the CPU_OPT header (fan 5). If it doesn't turn, bring
 * the fan controller back to its state after a power loss: then the pump runs at full speed and
 * the fans at a medium speed, without any settings or temperatures.
 */

#include <bootstate.h>
#include <console/console.h>
#include <delay.h>
#include <superio/hwm5_conf.h>
#include <timer.h>
#include <types.h>

#define ITE_EC_BASE		0x0a40	/* as in devicetree.cb */
#define EC_CONFIG		0x00
#define  EC_RESET		BIT(7)
#define EC_BANK_SELECT		0x06
#define EC_FAN_SEC_CTL		0x0c
#define  EC_FAN4_FAN5_TACHO	(BIT(4) | BIT(5))
#define EC_FAN_MAIN_CTL		0x13
#define  EC_FAN_MAIN_CTL_DEFAULT	0x77
#define EC_FAN4_PWM		0x7f
#define EC_FAN5_PWM		0xa7
#define EC_FAN5_TACHO_LOW	0x82
#define EC_FAN5_TACHO_HIGH	0x83

#define MIN_RPM			500
#define MAX_RPM			6000	/* The first count after power on can be wrong. */

static unsigned int pump_rpm(void)
{
	const uint16_t count = pnp_read_hwm5_index(ITE_EC_BASE, EC_FAN5_TACHO_HIGH) << 8 |
			       pnp_read_hwm5_index(ITE_EC_BASE, EC_FAN5_TACHO_LOW);

	return count && count != 0xffff ? 675000 / count : 0;
}

static bool pump_turns(void)
{
	const unsigned int rpm = pump_rpm();

	return rpm > MIN_RPM && rpm < MAX_RPM;
}

static void check_pump(void *unused)
{
	if (wait_ms(4000, pump_turns())) {
		printk(BIOS_INFO, "Water pump: %u rpm\n", pump_rpm());
		return;
	}

	printk(BIOS_ERR, "The water pump doesn't turn, resetting the fan controller\n");
	pnp_write_hwm5_index(ITE_EC_BASE, EC_BANK_SELECT, 0);
	pnp_write_hwm5_index(ITE_EC_BASE, EC_CONFIG, EC_RESET);
	mdelay(300);
	/* The reset doesn't change these two. */
	pnp_write_hwm5_index(ITE_EC_BASE, EC_FAN4_PWM, 0);
	pnp_write_hwm5_index(ITE_EC_BASE, EC_FAN5_PWM, 0);
	pnp_write_hwm5_index(ITE_EC_BASE, EC_FAN_SEC_CTL, EC_FAN4_FAN5_TACHO);
	pnp_write_hwm5_index(ITE_EC_BASE, EC_FAN_MAIN_CTL, EC_FAN_MAIN_CTL_DEFAULT);
	wait_ms(4000, pump_turns());
	printk(BIOS_ERR, "Water pump: %u rpm\n", pump_rpm());
}

BOOT_STATE_INIT_ENTRY(BS_POST_DEVICE, BS_ON_ENTRY, check_pump, NULL);
