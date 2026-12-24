/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef AMD_VERMEER_PCIE_H
#define AMD_VERMEER_PCIE_H

#include <types.h>

#define PCIE_CORE_COUNT			2
#define PCIE_PORTS_PER_CORE		8

/* Fields of PCI_EXP_LNKSTA */
#define LINK_STATUS_SPEED		0x00f
#define LINK_STATUS_WIDTH		0x3f0

/* SMN addresses: registers of a port, registers of a core */
#define PCIE_PORT_REG(core, port)	(0x11440000 + (core) * 0x400000 + (port) * 0x1000)
#define PCIE_CORE_REG(core)		(0x11480000 + (core) * 0x400000)

/* Port registers */
#define PCIE_TX_CNTL			0x080
#define  TX_FLUSH_TLP_DIS		BIT(15)
#define PCIE_TX_REQUESTER_ID		0x084
#define PCIE_LC_CNTL4			0x2d8
#define  LC_EQ_SEARCH_MODE_8GT(mode)	((mode) << 8)
#define  LC_USC_EQ_NOT_REQD_8GT		BIT(11)
#define  LC_BYPASS_EQ_REQ_PHASE_8GT	BIT(16)
#define PCIE_LC_CNTL8			0x374
#define  LC_EQ_SEARCH_MODE_16GT(mode)	((mode) << 0)
#define  LC_USC_EQ_NOT_REQD_16GT	BIT(8)
#define  LC_BYPASS_EQ_REQ_PHASE_16GT	BIT(11)
#define PCIE_LC_CNTL11			0x390
#define  LC_LOOPBACK_WAIT_FOR_ALL_LANES	BIT(13)

/* Core registers */
#define PCIE_CNTL2			0x070
#define  SLV_MEM_SD_EN			BIT(20)
#define  MST_MEM_SD_EN			BIT(22)
#define  REPLAY_MEM_SD_EN		BIT(23)
#define  SLV_MEM_DS_EN			BIT(29)
#define  MST_MEM_DS_EN			BIT(30)
#define  REPLAY_MEM_DS_EN		BIT(31)
#define PCIE_RX_CNTL2			0x074
#define  SLVCPL_MEM_SD_EN		BIT(13)
#define  SLVCPL_MEM_DS_EN		BIT(14)
#define PCIE_CI_CNTL			0x080
#define PCIE_STRAP_F0			0x2c0
#define  STRAP_F0_ATOMIC_EN		BIT(18)
#define  STRAP_F0_ATOMIC_ROUTING_EN	BIT(20)

/* The other straps are behind an index and a data register (SMN). */
#define PCIE_STRAP_INDEX(core)		(0x090497ac + (core) * 0x4000)
#define  PCIE_STRAP_ADDRESS(strap)	(0xfffe0000 | (strap))
#define PCIE_STRAP_DATA(core)		(PCIE_STRAP_INDEX(core) + 4)

enum pcie_core_strap {
	STRAP_AER_EN = 0x02,
	STRAP_TPH_EN = 0x0b,
	STRAP_ARI_EN = 0x17,
	STRAP_LTR_SUPPORTED = 0x1d,
	STRAP_ECRC_GEN_EN = 0x45,
	STRAP_ECRC_CHECK_EN = 0x46,
	STRAP_CPL_ABORT_ERR_EN = 0x58,
	STRAP_RXP_ACC_FULL_DIS = 0x5a,
	STRAP_ACS_FIRST = 0x6e,
	STRAP_ACS_LAST = 0x74,
	STRAP_SDP_UNIT_ID = 0x75,
	STRAP_GEN3_DIS = 0x7a,
	STRAP_GEN4_DIS = 0x84,
	STRAP_8GT_EQ_DS_RX_HINT = 0x9f,
	STRAP_8GT_EQ_US_RX_HINT = 0xa0,
	STRAP_8GT_EQ_DS_TX_PRESET = 0xa1,
	STRAP_8GT_EQ_US_TX_PRESET = 0xa2,
	STRAP_16GT_EQ_DS_TX_PRESET = 0xa3,
	STRAP_16GT_EQ_US_TX_PRESET = 0xa4,
	STRAP_ESM_FIRST = 0xaf,
	STRAP_ESM_LAST = 0xb8,
};

#define PCIE_PORT_STRAP(port, strap)	((strap) + (port) * 0x61)

enum pcie_port_strap {
	STRAP_SPC_MODE_8GT = 0xf9,
	STRAP_EXT_FMT_SUPPORTED = 0x10a,
	STRAP_E2E_TLP_PREFIX_EN = 0x10b,
};

/* Where the DXIO firmware put a link */
struct pcie_port {
	uint8_t core;
	uint8_t port;
	uint8_t devfn;
};

void pcie_init_cores(void);
void pcie_map_ports(const struct pcie_port *ports, size_t count);
void pcie_configure_ports(const struct pcie_port *ports, size_t count);
void pcie_finish_ports(const struct pcie_port *ports, size_t count);

#endif /* AMD_VERMEER_PCIE_H */
