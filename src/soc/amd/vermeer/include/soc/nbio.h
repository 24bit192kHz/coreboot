/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef AMD_VERMEER_NBIO_H
#define AMD_VERMEER_NBIO_H

#include <amdblocks/root_complex.h>
#include <types.h>

/* The SMU's MMIO window. The OS rings the CPPC doorbell in it. */
#define SMU_MMIO_BASE			0xfd000000

/* Host bridge 00:00.0, configuration space */
#define NB_TOP_OF_DRAM_SLOT1		0x90

/* IOHC (SMN) */
#define IOHC_REG(offset)		(SMN_IOHC_MISC_BASE_13E1 + (offset))
#define NB_LOWER_TOP_OF_DRAM2		IOHC_REG(0x064)
#define  NB_TOP_OF_DRAM2_ENABLE		BIT(0)
#define NB_UPPER_TOP_OF_DRAM2		IOHC_REG(0x068)
#define SB_LOCATION			IOHC_REG(0x07c)
#define NB_PROG_DEVICE_REMAP(port)	IOHC_REG(0x0b8 + (port) * 4)
#define SMU_BASE_ADDR_LO		IOHC_REG(0x2e8)
#define IOAPIC_BASE_ADDR_LO		IOHC_REG(0x2f0)
#define IOHC_BRIDGE_CNTL(bridge)	(0x13e31004 + (bridge) * 0x400)
#define  IOHC_BRIDGE_CNTL_BRIDGE_DIS	BIT(0)
#define  IOHC_BRIDGE_CNTL_CFG_DIS	BIT(2)
/* The bridges 08.2 and 08.3 have the registers 33 and 34. */
#define IOHC_BRIDGE_CNTL_SATA_GAP	15

/* IOMMU, I/O APIC and the internal devices behind 08.1 (SMN) */
#define IOMMU_L1_SB_LOCATION		0x15600024
#define IOMMU_L2_SB_LOCATION		0x1420112c
#define IOAPIC_BR_INTERRUPT_ROUTING(n)	(0x14600040 + (n) * 4)
#define NBIF1_INTR_LINE_ENABLE		0x1083a008	/* one bit per PCI function */
/* Straps of 07.1 (nbif 0) and 08.1 (nbif 1) */
#define NBIF_PORT_STRAP0(nbif)		(0x10431000 + (nbif) * 0x400000)
#define  NBIF_PORT_STRAP0_ACS_EN	BIT(2)
#define  NBIF_PORT_STRAP0_AER_EN	BIT(3)
/* Straps of the functions behind them */
#define NBIF_STRAP(nbif, func, n)	(0x10434000 + (nbif) * 0x400000 + (func) * 0x200 + (n) * 4)
#define  NBIF_STRAP0_FUNC_EN		BIT(28)
#define  NBIF_STRAP2_AER_EN		BIT(16)
#define  NBIF_STRAP2_ACS_EN		BIT(17)
#define  NBIF_STRAP4_FLR_EN		BIT(22)

void vermeer_nbio_init(void);
void vermeer_hide_unused_bridges(void);

#endif /* AMD_VERMEER_NBIO_H */
