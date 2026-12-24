/* SPDX-License-Identifier: GPL-2.0-only */

#include <acpi/acpi.h>
#include <arch/io.h>
#include <soc/iomap.h>
#include <soc/smu.h>

/*
 * The SMU of these CPUs doesn't put the system to sleep, the FCH does. The common SMI handler
 * has selected the state, and the FCH enters it as soon as SLP_EN gets set.
 */
void smu_sx_entry(void)
{
	outw(inw(ACPI_PM1_CNT_BLK) | SLP_EN, ACPI_PM1_CNT_BLK);
}
