/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/acpi.h>
#include <amdblocks/amd_pci_util.h>
#include <amdblocks/gpio.h>
#include <commonlib/helpers.h>
#include <device/device.h>
#include <gpio.h>
#include <types.h>

static const struct soc_amd_gpio gpio_table[] = {
	PAD_GPO(GPIO_3, LOW),			/* M2A_CPU reset */
	PAD_NF(GPIO_17, USB_OC1_L, PULL_NONE),
	PAD_NFO(GPIO_26, PCIE_RST_L, HIGH),	/* Common reset, besides the three below */
	PAD_NF(GPIO_91, SPKR, PULL_NONE),
	PAD_NF(GPIO_115, CLK_REQ1_L, PULL_UP),
	PAD_GPO(GPIO_136, LOW),			/* PCIEX16 reset */
	PAD_GPO(GPIO_140, HIGH),		/* B550 reset */

	/*
	 * One pin for each fan header: PWM while it floats, control by voltage when it is low.
	 * PWM fans tick at a low voltage.
	 */
	PAD_GPI(GPIO_5, PULL_NONE),
	PAD_GPI(GPIO_21, PULL_NONE),
	PAD_GPI(GPIO_135, PULL_NONE),
	PAD_GPI(GPIO_138, PULL_NONE),
	PAD_GPI(GPIO_141, PULL_NONE),
};

static const struct fch_irq_routing fch_irq_map[] = {
	{ PIRQ_A,	12,		PIRQ_NC },
	{ PIRQ_B,	14,		PIRQ_NC },
	{ PIRQ_C,	15,		PIRQ_NC },
	{ PIRQ_D,	12,		PIRQ_NC },
	{ PIRQ_E,	14,		PIRQ_NC },
	{ PIRQ_F,	15,		PIRQ_NC },
	{ PIRQ_G,	12,		PIRQ_NC },
	{ PIRQ_H,	14,		PIRQ_NC },

	{ PIRQ_SCI,	ACPI_SCI_IRQ,	ACPI_SCI_IRQ },
	{ PIRQ_SATA,	PIRQ_NC,	PIRQ_NC },
	{ PIRQ_GPIO,	11,		11 },
	{ PIRQ_I2C0,	PIRQ_NC,	PIRQ_NC },
	{ PIRQ_I2C1,	PIRQ_NC,	PIRQ_NC },
	{ PIRQ_I2C2,	PIRQ_NC,	PIRQ_NC },
	{ PIRQ_I2C3,	PIRQ_NC,	PIRQ_NC },
	{ PIRQ_UART0,	PIRQ_NC,	PIRQ_NC },
	{ PIRQ_UART1,	PIRQ_NC,	PIRQ_NC },

	/* The MISC registers are not interrupt numbers */
	{ PIRQ_MISC,	0xfa,		0x00 },
	{ PIRQ_MISC0,	0x91,		0x00 },
};

const struct fch_irq_routing *mb_get_fch_irq_mapping(size_t *length)
{
	*length = ARRAY_SIZE(fch_irq_map);
	return fch_irq_map;
}

static void mainboard_init(void *chip_info)
{
	gpio_configure_pads(gpio_table, ARRAY_SIZE(gpio_table));
}

struct chip_operations mainboard_ops = {
	.init = mainboard_init,
};
