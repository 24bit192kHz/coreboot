/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/smn.h>
#include <commonlib/helpers.h>
#include <device/pci_def.h>
#include <soc/nbio.h>
#include <types.h>
#include "pcie.h"

struct pcie_setting {
	uint16_t reg;
	uint32_t mask;
	uint32_t value;
};

struct pcie_strap {
	uint16_t strap;
	uint8_t value;
};

static void apply_settings(uint32_t base, const struct pcie_setting *settings, size_t count)
{
	for (size_t i = 0; i < count; i++)
		smn_clrsetbits32(base + settings[i].reg, settings[i].mask, settings[i].value);
}

static void write_strap(unsigned int core, unsigned int strap, uint32_t value)
{
	smn_write32(PCIE_STRAP_INDEX(core), PCIE_STRAP_ADDRESS(strap));
	smn_write32(PCIE_STRAP_DATA(core), value);
}

static void write_straps(unsigned int core, const struct pcie_strap *straps, size_t count)
{
	for (size_t i = 0; i < count; i++)
		write_strap(core, straps[i].strap, straps[i].value);
}

static void write_port_straps(const struct pcie_port *port, const struct pcie_strap *straps,
			      size_t count)
{
	for (size_t i = 0; i < count; i++)
		write_strap(port->core, PCIE_PORT_STRAP(port->port, straps[i].strap),
			    straps[i].value);
}

void pcie_init_cores(void)
{
	static const struct pcie_setting settings[] = {
		{ PCIE_STRAP_F0, 0, STRAP_F0_ATOMIC_EN | STRAP_F0_ATOMIC_ROUTING_EN },
		/* Let the memories of the buffers sleep while no link needs them. */
		{ PCIE_CNTL2, 0,
		  SLV_MEM_SD_EN | MST_MEM_SD_EN | REPLAY_MEM_SD_EN |
		  SLV_MEM_DS_EN | MST_MEM_DS_EN | REPLAY_MEM_DS_EN },
		{ PCIE_RX_CNTL2, 0, SLVCPL_MEM_SD_EN | SLVCPL_MEM_DS_EN },
	};

	for (unsigned int core = 0; core < PCIE_CORE_COUNT; core++)
		apply_settings(PCIE_CORE_REG(core), settings, ARRAY_SIZE(settings));
}

/* Give each port the root port that the board wants for its link. */
static void map_root_ports(const struct pcie_port *ports, size_t count)
{
	uint8_t map[] = {
		PCI_DEVFN(1, 1), PCI_DEVFN(1, 2), PCI_DEVFN(1, 3), PCI_DEVFN(1, 4),
		PCI_DEVFN(1, 5), PCI_DEVFN(1, 6), PCI_DEVFN(1, 7), PCI_DEVFN(2, 1),
		PCI_DEVFN(3, 1), PCI_DEVFN(3, 2), PCI_DEVFN(3, 3), PCI_DEVFN(3, 4),
		PCI_DEVFN(3, 5), PCI_DEVFN(3, 6), PCI_DEVFN(3, 7), PCI_DEVFN(4, 1),
	};

	for (size_t i = 0; i < count; i++) {
		uint8_t *const own = &map[ports[i].core * PCIE_PORTS_PER_CORE + ports[i].port];

		for (size_t j = 0; j < ARRAY_SIZE(map); j++) {
			if (map[j] == ports[i].devfn)
				SWAP(map[j], *own);
		}
	}

	for (size_t i = 0; i < ARRAY_SIZE(map); i++)
		smn_clrsetbits32(NB_PROG_DEVICE_REMAP(i), 0xff, map[i]);
}

static void set_core_straps(unsigned int core)
{
	static const struct pcie_strap straps[] = {
		{ STRAP_8GT_EQ_DS_RX_HINT, 3 },
		{ STRAP_8GT_EQ_US_RX_HINT, 3 },
		{ STRAP_8GT_EQ_DS_TX_PRESET, 7 },
		{ STRAP_8GT_EQ_US_TX_PRESET, 7 },
		{ STRAP_16GT_EQ_DS_TX_PRESET, 7 },
		{ STRAP_16GT_EQ_US_TX_PRESET, 5 },
		{ STRAP_RXP_ACC_FULL_DIS, 1 },
		{ STRAP_GEN3_DIS, 0 },
		{ STRAP_GEN4_DIS, 0 },
		{ STRAP_CPL_ABORT_ERR_EN, 0 },
		{ STRAP_AER_EN, 0 },
		{ STRAP_ECRC_GEN_EN, 1 },
		{ STRAP_ECRC_CHECK_EN, 1 },
		{ STRAP_TPH_EN, 1 },
		{ STRAP_LTR_SUPPORTED, 1 },
		{ STRAP_ARI_EN, 0 },
	};

	write_strap(core, STRAP_SDP_UNIT_ID, core + 2);
	write_straps(core, straps, ARRAY_SIZE(straps));
	for (unsigned int strap = STRAP_ACS_FIRST; strap <= STRAP_ACS_LAST; strap++)
		write_strap(core, strap, 1);
	for (unsigned int strap = STRAP_ESM_FIRST; strap <= STRAP_ESM_LAST; strap++)
		write_strap(core, strap, 1);
}

/* The DXIO firmware knows which port gets which lanes, but has not set up the ports yet. */
void pcie_map_ports(const struct pcie_port *ports, size_t count)
{
	/* Run the whole equalization at Gen3 and Gen4. */
	static const struct pcie_setting settings[] = {
		{ PCIE_LC_CNTL4, LC_BYPASS_EQ_REQ_PHASE_8GT | LC_USC_EQ_NOT_REQD_8GT |
		  LC_EQ_SEARCH_MODE_8GT(3), 0 },
		{ PCIE_LC_CNTL8, LC_BYPASS_EQ_REQ_PHASE_16GT | LC_USC_EQ_NOT_REQD_16GT |
		  LC_EQ_SEARCH_MODE_16GT(3), 0 },
		{ PCIE_LC_CNTL11, 0, LC_LOOPBACK_WAIT_FOR_ALL_LANES },
	};
	static const struct pcie_strap straps[] = {
		{ STRAP_EXT_FMT_SUPPORTED, 1 },
		{ STRAP_E2E_TLP_PREFIX_EN, 1 },
		{ STRAP_SPC_MODE_8GT, 1 },
	};

	map_root_ports(ports, count);

	for (unsigned int core = 0; core < PCIE_CORE_COUNT; core++)
		set_core_straps(core);

	for (size_t i = 0; i < count; i++) {
		apply_settings(PCIE_PORT_REG(ports[i].core, ports[i].port), settings,
			       ARRAY_SIZE(settings));
		write_port_straps(&ports[i], straps, ARRAY_SIZE(straps));
	}
}

/* The ports are set up. Training starts as soon as the DXIO firmware continues. */
void pcie_configure_ports(const struct pcie_port *ports, size_t count)
{
	/* AMD doesn't document these. The values are those of the vendor firmware. */
	static const struct pcie_setting core_settings[] = {
		{ 0x4d4, 0, 0x00000004 },
		{ 0x4d8, 0x000fff80, 0x00064b80 },
		{ 0x4dc, 0x00f80000, 0x00780000 },
		{ PCIE_CI_CNTL, 0, BIT(31) },
	};

	for (size_t i = 0; i < count; i++)
		smn_clrsetbits32(PCIE_PORT_REG(ports[i].core, ports[i].port) + PCIE_TX_CNTL,
				 TX_FLUSH_TLP_DIS, 0);

	for (unsigned int core = 0; core < PCIE_CORE_COUNT; core++)
		apply_settings(PCIE_CORE_REG(core), core_settings, ARRAY_SIZE(core_settings));
}

/* Error messages of a port carry its device and function number. */
void pcie_finish_ports(const struct pcie_port *ports, size_t count)
{
	for (size_t i = 0; i < count; i++)
		smn_clrsetbits32(PCIE_PORT_REG(ports[i].core, ports[i].port) +
				 PCIE_TX_REQUESTER_ID, 0xffff, ports[i].devfn);
}
