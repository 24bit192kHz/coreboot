/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef AMD_VERMEER_DXIO_FW_H
#define AMD_VERMEER_DXIO_FW_H

#include <types.h>

/*
 * The DXIO firmware in the SMU sets up the PHYs and trains the PCIe links. The first argument
 * of SMC_MSG_DXIO_REQUEST is the operation, and on return its result.
 */
enum dxio_op {
	DXIO_OP_INIT = 0x00,
	DXIO_OP_GET_SM_STATE = 0x09,
	DXIO_OP_GET_ENGINE_CONFIG = 0x14,
	DXIO_OP_SET_VAR = 0x22,
	DXIO_OP_LOAD_DATA = 0x23,
	DXIO_OP_LOAD_CAPS = 0x24,
	DXIO_OP_SET_RUNTIME_PROP = 0x3a,
	DXIO_OP_SM_START = 0x307,
	DXIO_OP_SM_RESUME = 0x308,
	DXIO_OP_SET_LINK_SPEED = 0x810,
};

#define DXIO_RESULT_OK			3

/* DXIO_OP_SET_VAR */
#define DXIO_VAR_SKIP_PSP		0x0d
#define DXIO_VAR_RET_AFTER_MAP		0x0e
#define DXIO_VAR_RET_AFTER_CONF		0x0f
#define DXIO_VAR_ANCILLARY_V1		0x10
#define DXIO_VAR_PHY_PROG		0x14
#define DXIO_VAR_UNKNOWN_1F		0x1f
#define DXIO_VAR_PCIE_COMPL		0x23

/* DXIO_OP_LOAD_DATA */
#define DXIO_DATA_MACPCS		2
#define DXIO_DATA_ENGINE_CONFIG		3
#define DXIO_DATA_GPIO			5

/* DXIO_OP_SET_RUNTIME_PROP */
#define DXIO_ENGINE_PCIE		1
#define DXIO_RT_SET_CONF		0x00
#define  DXIO_RT_SET_CONF_TX_FIFO_MODE	0x09

/* DXIO_OP_GET_SM_STATE returns an event and its argument. */
#define DXIO_EVENT_NONE			0
#define DXIO_EVENT_SM			2
#define DXIO_EVENT_RESET		4

enum dxio_sm_state {
	DXIO_SM_CONFIGURED = 0x05,
	DXIO_SM_EARLY_TRAINED = 0x07,
	DXIO_SM_DONE = 0x0d,
	DXIO_SM_MAPPED = 0x0f,
};

struct dxio_engine {
	uint8_t type;
	uint8_t hotplug;
	uint8_t start_lane;
	uint8_t end_lane;
	uint8_t gpio_group;
	uint8_t reset_group;
	uint8_t reserved_06[6];
	uint32_t devfn;
	uint32_t link_caps;
	uint32_t eq_caps;
	uint8_t core;		/* assigned by the DXIO firmware */
	uint8_t port;		/* assigned by the DXIO firmware */
	uint8_t reserved_1a[3];
	uint8_t link_train;
	uint8_t reserved_1e[10];
} __packed;

#define DXIO_GROUP_UNUSED		1

/* link_caps */
#define DXIO_LINK_PRESENT		BIT(0)
#define DXIO_LINK_EARLY_TRAIN		BIT(1)
#define DXIO_LINK_MAX_SPEED(gen)	((gen) << 4)
#define DXIO_LINK_EN_OFF_CONFIG		BIT(19)
#define DXIO_LINK_OFF_UNUSED		BIT(20)

/* eq_caps */
#define DXIO_EQ_MODE(mode)		(mode)
#define DXIO_EQ_OVERRIDE		BIT(2)

#define DXIO_LINK_TRAINED		14

#define DXIO_MAX_ENGINES		6

struct dxio_config {
	uint8_t reserved_00[12];
	uint16_t engine_count;
	uint8_t reserved_0e[2];
	struct dxio_engine engines[DXIO_MAX_ENGINES];
	uint8_t reserved_tail[8];
} __packed __aligned(64);

_Static_assert(sizeof(struct dxio_engine) == 40, "Unexpected DXIO engine size");

#endif /* AMD_VERMEER_DXIO_FW_H */
