/* SPDX-License-Identifier: GPL-2.0-only */

#include <device/azalia_device.h>

static const u32 realtek_alcs1200a_verbs[] = {
	AZALIA_SUBVENDOR(0, 0x1458a0cf),
	AZALIA_RESET(0x01),
	AZALIA_PIN_CFG(0, 0x11, 0x403fc540),
	AZALIA_PIN_CFG(0, 0x14, 0x01014010),
	AZALIA_PIN_CFG(0, 0x15, 0x01011012),
	AZALIA_PIN_CFG(0, 0x16, 0x01016011),
	AZALIA_PIN_CFG(0, 0x17, 0x411111f0),
	AZALIA_PIN_CFG(0, 0x18, 0x01a19040),
	AZALIA_PIN_CFG(0, 0x19, 0x02a19050),
	AZALIA_PIN_CFG(0, 0x1a, 0x0181304f),
	AZALIA_PIN_CFG(0, 0x1b, 0x02214020),
	AZALIA_PIN_CFG(0, 0x1e, 0x01452130),
};

const u32 pc_beep_verbs[] = {};

static struct azalia_codec mainboard_azalia_codecs[] = {
	{
		.name         = "Realtek ALCS1200A",
		.vendor_id    = 0x10ec0b00,
		.subsystem_id = 0x1458a0cf,
		.address      = 0,
		.verbs        = realtek_alcs1200a_verbs,
		.verb_count   = ARRAY_SIZE(realtek_alcs1200a_verbs),
	},
};

AZALIA_ARRAY_SIZES;
