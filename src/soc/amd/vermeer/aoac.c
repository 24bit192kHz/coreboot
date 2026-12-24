/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/aoac.h>
#include <soc/aoac_defs.h>
#include <types.h>

/* Devices that the early FCH setup switches on */
static const unsigned int aoac_devs[] = {
	FCH_AOAC_DEV_AMBA,
	/* An OS leaves a controller off that it finds off, and the vendor firmware needs them. */
	FCH_AOAC_DEV_I2C0,
	FCH_AOAC_DEV_I2C1,
	FCH_AOAC_DEV_I2C2,
	FCH_AOAC_DEV_I2C3,
	FCH_AOAC_DEV_ESPI,
#if CONFIG(AMD_SOC_CONSOLE_UART)
	FCH_AOAC_UART_FOR_CONSOLE,
#endif
};

const unsigned int *soc_get_aoac_devices(size_t *num)
{
	*num = ARRAY_SIZE(aoac_devs);
	return aoac_devs;
}
