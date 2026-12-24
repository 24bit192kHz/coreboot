/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/smu.h>
#include <console/console.h>
#include <cpu/x86/cache.h>
#include <delay.h>
#include <device/device.h>
#include <device/pci.h>
#include <gpio.h>
#include <soc/dxio.h>
#include <soc/smu.h>
#include <stddef.h>
#include <string.h>
#include <timer.h>
#include <types.h>
#include "dxio_fw.h"
#include "pcie.h"

#define DXIO_TIMEOUT_MS			10000
#define LINK_SPEED_TIMEOUT_MS		1000
#define CHIPSET_LINK_SPEED		3

/* Bus number of the chipset until the PCI enumeration */
#define EARLY_CHIPSET_BUS		2

/* The DXIO firmware reads and writes this with DMA. */
static struct dxio_config config;

static enum cb_err dxio_rpc(uint32_t op, uint32_t args[SMU_NUM_ARGS])
{
	struct smu_payload payload;

	memcpy(payload.msg, args, sizeof(payload.msg));
	payload.msg[0] = op;
	if (send_smu_message(SMC_MSG_DXIO_REQUEST, &payload) != CB_SUCCESS ||
	    (payload.msg[0] & 0xff) != DXIO_RESULT_OK) {
		printk(BIOS_ERR, "DXIO operation 0x%x failed: 0x%x\n", op, payload.msg[0]);
		return CB_ERR;
	}
	memcpy(args, payload.msg, sizeof(payload.msg));
	return CB_SUCCESS;
}

static enum cb_err dxio_simple_rpc(uint32_t op)
{
	uint32_t args[SMU_NUM_ARGS] = { 0 };

	return dxio_rpc(op, args);
}

static enum cb_err dxio_set_var(uint32_t var, uint32_t value)
{
	uint32_t args[SMU_NUM_ARGS] = { 0, var, value };

	return dxio_rpc(DXIO_OP_SET_VAR, args);
}

/* Tell the DXIO firmware that there is no data of the given type. */
static enum cb_err dxio_load_empty(uint32_t type)
{
	uint32_t args[SMU_NUM_ARGS] = { 0, 0, 0, 0, 1, type };

	return dxio_rpc(DXIO_OP_LOAD_DATA, args);
}

static uint32_t config_dwords(void)
{
	return (offsetof(struct dxio_config, engines) + sizeof(config.reserved_tail) +
		config.engine_count * sizeof(struct dxio_engine)) / sizeof(uint32_t);
}

static enum cb_err dxio_load_config(void)
{
	uint32_t args[SMU_NUM_ARGS] = {
		0, 0, (uintptr_t)&config, config_dwords(), 0, DXIO_DATA_ENGINE_CONFIG
	};

	wbinvd();
	return dxio_rpc(DXIO_OP_LOAD_DATA, args);
}

static enum cb_err dxio_get_config(void)
{
	uint32_t args[SMU_NUM_ARGS] = { 0, 0, (uintptr_t)&config, config_dwords() };

	wbinvd();
	return dxio_rpc(DXIO_OP_GET_ENGINE_CONFIG, args);
}

static enum cb_err dxio_set_runtime_prop(uint32_t engine, uint32_t prop, uint32_t arg1,
					 uint32_t arg2)
{
	uint32_t args[SMU_NUM_ARGS] = { 0, engine, prop, arg1, arg2 };

	return dxio_rpc(DXIO_OP_SET_RUNTIME_PROP, args);
}

static void build_config(const struct vermeer_pcie_port *ports, size_t count)
{
	memset(&config, 0, sizeof(config));
	config.engine_count = count;
	for (size_t i = 0; i < count; i++) {
		config.engines[i] = (struct dxio_engine) {
			.type = DXIO_ENGINE_PCIE,
			.start_lane = ports[i].first_lane,
			.end_lane = ports[i].last_lane,
			.gpio_group = DXIO_GROUP_UNUSED,
			/* Comes back in a reset event */
			.reset_group = DXIO_GROUP_UNUSED + 1 + i,
			.devfn = ports[i].devfn,
			.link_caps = DXIO_LINK_PRESENT | DXIO_LINK_EN_OFF_CONFIG |
				     DXIO_LINK_OFF_UNUSED,
			.eq_caps = DXIO_EQ_MODE(3) | DXIO_EQ_OVERRIDE,
		};
		/* The chipset gets its firmware at Gen1 and is faster afterwards. */
		if (ports[i].chipset)
			config.engines[i].link_caps |= DXIO_LINK_EARLY_TRAIN |
						       DXIO_LINK_MAX_SPEED(1);
	}
}

static size_t get_assigned_ports(struct pcie_port ports[DXIO_MAX_ENGINES])
{
	for (size_t i = 0; i < config.engine_count; i++) {
		const struct dxio_engine *engine = &config.engines[i];

		if (engine->core >= PCIE_CORE_COUNT || engine->port >= PCIE_PORTS_PER_CORE) {
			printk(BIOS_ERR, "PCIe lanes %u-%u: invalid port %u of core %u\n",
			       engine->start_lane, engine->end_lane, engine->port,
			       engine->core);
			return 0;
		}
		ports[i] = (struct pcie_port) {
			.core = engine->core,
			.port = engine->port,
			.devfn = engine->devfn,
		};
	}
	return config.engine_count;
}

static enum cb_err start_training(void)
{
	if (dxio_simple_rpc(DXIO_OP_INIT) ||
	    /* Stop after these two steps, so that the registers can be set up. */
	    dxio_set_var(DXIO_VAR_RET_AFTER_MAP, 1) ||
	    dxio_set_var(DXIO_VAR_RET_AFTER_CONF, 1) ||
	    dxio_set_var(DXIO_VAR_ANCILLARY_V1, 1) ||
	    dxio_set_var(DXIO_VAR_UNKNOWN_1F, 1) ||
	    dxio_set_var(DXIO_VAR_PHY_PROG, 1) ||
	    dxio_set_var(DXIO_VAR_SKIP_PSP, 0) ||
	    dxio_simple_rpc(DXIO_OP_LOAD_CAPS) ||
	    dxio_load_empty(DXIO_DATA_MACPCS) ||
	    dxio_load_empty(DXIO_DATA_GPIO) ||
	    dxio_load_config() ||
	    dxio_set_runtime_prop(DXIO_ENGINE_PCIE, DXIO_RT_SET_CONF,
				  DXIO_RT_SET_CONF_TX_FIFO_MODE, 1) ||
	    dxio_set_var(DXIO_VAR_PCIE_COMPL, 1))
		return CB_ERR;

	return dxio_simple_rpc(DXIO_OP_SM_START);
}

static void set_downstream_bus(struct device *root, uint8_t bus)
{
	pci_write_config8(root, PCI_SECONDARY_BUS, bus);
	pci_write_config8(root, PCI_SUBORDINATE_BUS, bus);
}

/* The DXIO firmware goes on to access the chipset behind the link that it trained first. */
static enum cb_err dxio_set_chipset_bus(const struct vermeer_pcie_port *ports)
{
	if (dxio_get_config())
		return CB_ERR;

	for (size_t i = 0; i < config.engine_count; i++) {
		struct device *root = pcidev_path_on_root(ports[i].devfn);

		if (!ports[i].chipset || !root)
			continue;
		set_downstream_bus(root, EARLY_CHIPSET_BUS);
		config.engines[i].devfn = EARLY_CHIPSET_BUS << 8;
	}

	return dxio_load_config();
}

static enum cb_err train_links(const struct vermeer_pcie_port *ports)
{
	struct pcie_port assigned[DXIO_MAX_ENGINES];
	struct stopwatch sw;
	size_t count = 0;

	if (start_training())
		return CB_ERR;

	stopwatch_init_msecs_expire(&sw, DXIO_TIMEOUT_MS);
	while (!stopwatch_expired(&sw)) {
		uint32_t args[SMU_NUM_ARGS] = { 0 };

		if (dxio_rpc(DXIO_OP_GET_SM_STATE, args))
			return CB_ERR;

		const uint8_t event = args[1];
		const uint32_t state = args[2];

		if (event == DXIO_EVENT_NONE || (event == DXIO_EVENT_SM && state == DXIO_SM_DONE)) {
			pcie_finish_ports(assigned, count);
			return dxio_get_config();
		}

		if (event == DXIO_EVENT_RESET) {
			const uint32_t index = args[3] - DXIO_GROUP_UNUSED - 1;

			if (index < config.engine_count)
				gpio_set(ports[index].reset_gpio, state);
			/* 10 ms in reset, then the 100 ms that PCIe gives a device to start */
			mdelay(state ? 100 : 10);
		} else if (event == DXIO_EVENT_SM && state == DXIO_SM_MAPPED) {
			if (dxio_get_config())
				return CB_ERR;
			count = get_assigned_ports(assigned);
			if (!count)
				return CB_ERR;
			pcie_map_ports(assigned, count);
		} else if (event == DXIO_EVENT_SM && state == DXIO_SM_CONFIGURED) {
			pcie_configure_ports(assigned, count);
		} else if (event == DXIO_EVENT_SM && state == DXIO_SM_EARLY_TRAINED) {
			if (dxio_set_chipset_bus(ports))
				return CB_ERR;
		}

		if (dxio_simple_rpc(DXIO_OP_SM_RESUME))
			return CB_ERR;
		mdelay(1);
	}

	return CB_ERR;
}

void vermeer_train_pcie_links(void)
{
	size_t count;
	const struct vermeer_pcie_port *ports = mainboard_get_pcie_ports(&count);

	if (count > DXIO_MAX_ENGINES) {
		printk(BIOS_ERR, "Too many PCIe ports\n");
		return;
	}

	pcie_init_cores();
	build_config(ports, count);
	if (train_links(ports))
		printk(BIOS_ERR, "PCIe link training failed\n");

	/* Only scan behind the ports that have a link. */
	for (size_t i = 0; i < count; i++) {
		struct device *dev = pcidev_path_on_root(ports[i].devfn);
		const bool trained = config.engines[i].link_train == DXIO_LINK_TRAINED;

		printk(BIOS_INFO, "PCIe lanes %u-%u: %s\n", ports[i].first_lane,
		       ports[i].last_lane, trained ? "trained" : "no link");
		if (!dev)
			continue;
		dev->enabled = trained;
		if (ports[i].chipset)
			set_downstream_bus(dev, 0);
	}
}

void vermeer_speed_up_chipset_link(void)
{
	size_t count;
	const struct vermeer_pcie_port *ports = mainboard_get_pcie_ports(&count);

	for (size_t i = 0; i < MIN(count, config.engine_count); i++) {
		uint32_t args[SMU_NUM_ARGS] = { 0, DXIO_ENGINE_PCIE, CHIPSET_LINK_SPEED, i };
		struct device *root = pcidev_path_on_root(ports[i].devfn);

		if (!ports[i].chipset || !is_dev_enabled(root))
			continue;

		const unsigned int cap = pci_find_capability(root, PCI_CAP_ID_PCIE);

		if (dxio_rpc(DXIO_OP_SET_LINK_SPEED, args) ||
		    !wait_ms(LINK_SPEED_TIMEOUT_MS,
			     (pci_read_config16(root, cap + PCI_EXP_LNKSTA) &
			      LINK_STATUS_SPEED) == CHIPSET_LINK_SPEED))
			printk(BIOS_ERR, "The chipset's link is still slow\n");
	}
}
