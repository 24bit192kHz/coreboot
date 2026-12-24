/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/acpi.h>
#include <amdblocks/acpimmio.h>
#include <amdblocks/aoac.h>
#include <amdblocks/gpio.h>
#include <amdblocks/i2c.h>
#include <amdblocks/reset.h>
#include <amdblocks/smi.h>
#include <cpu/x86/smm.h>
#include <device/device.h>
#include <soc/aoac_defs.h>
#include <soc/iomap.h>
#include <soc/smi.h>
#include <soc/southbridge.h>
#include <static.h>
#include <types.h>

static void fch_init_acpi_ports(void)
{
	pm_write16(PM_EVT_BLK, ACPI_PM_EVT_BLK);
	pm_write16(PM1_CNT_BLK, ACPI_PM1_CNT_BLK);
	pm_write16(PM_TMR_BLK, ACPI_PM_TMR_BLK);
	pm_write16(PM_GPE0_BLK, ACPI_GPE0_BLK);

	/* APMC - SMI Command Port */
	pm_write16(PM_ACPI_SMI_CMD, APM_CNT);
	configure_smi(SMITYPE_SMI_CMD_PORT, SMI_MODE_SMI);

	/*
	 * Let the FCH enter S4 and S5 by itself. The common SMI handler would ask the SMU to
	 * do it, and the SMU of a Vermeer CPU doesn't.
	 */
	configure_smi(SMITYPE_SLP_TYP, SMI_MODE_DISABLE);
	pm_write32(PM_PCI_CTRL,
		   (pm_read32(PM_PCI_CTRL) & ~FORCE_SLPSTATE_RETRY) | FORCE_STPCLK_RETRY);
	pm_write8(PM_RST_CTRL1, pm_read8(PM_RST_CTRL1) | SLPTYPE_CONTROL_EN);

	/* Decode ACPI registers and enable standard features */
	pm_write8(PM_ACPI_CONF, PM_ACPI_DECODE_STD |
				PM_ACPI_GLOBAL_EN |
				PM_ACPI_RTC_EN_EN |
				PM_ACPI_TIMER_EN_EN);
}

/* Super I/O chips use this clock. */
static void fch_enable_48mhz_output(void)
{
	misc_write32(MISC_CLK_CNTL1, misc_read32(MISC_CLK_CNTL1) | BP_X48M0_OUTPUT_EN);
}

void fch_init(void *chip_info)
{
	set_resets_to_cold();
	fch_enable_48mhz_output();
	if (!is_dev_enabled(DEV_PTR(sdhci)))
		power_off_aoac_device(FCH_AOAC_DEV_SD);
	i2c_soc_init();
	fch_init_acpi_ports();
	acpi_pm_gpe_add_events_print_events();
	gpio_add_events();
}
