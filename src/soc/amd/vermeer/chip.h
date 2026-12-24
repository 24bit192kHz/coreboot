/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef VERMEER_CHIP_H
#define VERMEER_CHIP_H

#include <amdblocks/chip.h>
#include <amdblocks/i2c.h>
#include <drivers/i2c/designware/dw_i2c.h>
#include <soc/iomap.h>
#include <types.h>

struct soc_amd_vermeer_config {
	struct soc_amd_common_config common_config;

	bool above_4g_mmio;

	/*
	 * What the board can deliver and cool. The CPU also has its own limits. Full scale is
	 * the current for which the voltage controller reports its highest value.
	 */
	uint16_t tdp_w;
	uint16_t ppt_w;
	uint16_t tdc_a;
	uint16_t edc_a;
	uint16_t cpu_full_scale_a;
	uint16_t soc_full_scale_a;

	/* Number of USB 2.0 ports of the CPU that the board uses. 0: all six */
	uint8_t usb2_port_count;

	/* Bit mask of the I2C buses to reset by toggling SCL, see soc/i2c.h */
	uint8_t i2c_scl_reset;
	struct dw_i2c_bus_config i2c[I2C_CTRLR_COUNT];
	struct i2c_pad_control i2c_pad[I2C_CTRLR_COUNT];
};

typedef struct soc_amd_vermeer_config soc_amd_config_t;

#endif /* VERMEER_CHIP_H */
