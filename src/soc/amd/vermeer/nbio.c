/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/amd_pci_util.h>
#include <amdblocks/smn.h>
#include <cpu/amd/mtrr.h>
#include <device/device.h>
#include <device/pci_ops.h>
#include <soc/iomap.h>
#include <soc/nbio.h>
#include <soc/pci_devs.h>
#include <static.h>
#include <types.h>

/* INTx routing of the bridges, in the order of the routing registers */
static const struct pci_routing_info routing_table[] = {
	{ PCI_DEVFN(1, 1), 0, PCI_SWIZZLE_ABCD, 16 },
	{ PCI_DEVFN(1, 2), 1, PCI_SWIZZLE_ABCD, 17 },
	{ PCI_DEVFN(1, 3), 2, PCI_SWIZZLE_ABCD, 18 },
	{ PCI_DEVFN(1, 4), 3, PCI_SWIZZLE_ABCD, 19 },
	{ PCI_DEVFN(1, 5), 4, PCI_SWIZZLE_ABCD, 16 },
	{ PCI_DEVFN(1, 6), 5, PCI_SWIZZLE_ABCD, 17 },
	{ PCI_DEVFN(1, 7), 6, PCI_SWIZZLE_ABCD, 18 },
	{ PCI_DEVFN(2, 1), 7, PCI_SWIZZLE_ABCD, 19 },
	{ PCI_DEVFN(3, 1), 7, PCI_SWIZZLE_CDAB, 12 },
	{ PCI_DEVFN(3, 2), 6, PCI_SWIZZLE_CDAB, 13 },
	{ PCI_DEVFN(3, 3), 5, PCI_SWIZZLE_CDAB, 14 },
	{ PCI_DEVFN(3, 4), 4, PCI_SWIZZLE_CDAB, 15 },
	{ PCI_DEVFN(3, 5), 3, PCI_SWIZZLE_CDAB, 12 },
	{ PCI_DEVFN(3, 6), 2, PCI_SWIZZLE_CDAB, 13 },
	{ PCI_DEVFN(3, 7), 1, PCI_SWIZZLE_CDAB, 14 },
	{ PCI_DEVFN(4, 1), 0, PCI_SWIZZLE_CDAB, 15 },
	{ PCI_DEVFN(7, 1), 2, PCI_SWIZZLE_DABC, 10 },
	{ PCI_DEVFN(8, 1), 3, PCI_SWIZZLE_DABC, 11 },
	{ PCI_DEVFN(8, 2), 4, PCI_SWIZZLE_DABC,  8 },
	{ PCI_DEVFN(8, 3), 5, PCI_SWIZZLE_DABC,  9 },
};

const struct pci_routing_info *get_pci_routing_table(size_t *entries)
{
	*entries = ARRAY_SIZE(routing_table);
	return routing_table;
}

static void init_interrupt_routing(void)
{
	for (size_t i = 0; i < ARRAY_SIZE(routing_table); i++)
		smn_write32(IOAPIC_BR_INTERRUPT_ROUTING(i),
			    routing_table[i].bridge_irq << 16 |
			    routing_table[i].swizzle << 4 | routing_table[i].group);

	/* Without this, no interrupt of the USB and HDA controllers reaches a core. */
	smn_write32(NBIF1_INTR_LINE_ENABLE, BIT(PCI_FUNC(XHCI_DEVFN)) |
		    BIT(PCI_FUNC(HDA_DEVFN)));
}

static void init_internal_devices(const struct device *bridge, unsigned int nbif,
				  unsigned int functions)
{
	/* With these PCIe features an OS can isolate and reset each device. */
	smn_clrsetbits32(NBIF_PORT_STRAP0(nbif), 0,
			 NBIF_PORT_STRAP0_AER_EN | NBIF_PORT_STRAP0_ACS_EN);

	for (unsigned int i = 0; i < functions; i++) {
		const struct device *dev = pcidev_path_behind(bridge->downstream,
							      PCI_DEVFN(0, i));

		if (dev && !dev->enabled)
			smn_clrsetbits32(NBIF_STRAP(nbif, i, 0), NBIF_STRAP0_FUNC_EN, 0);

		smn_clrsetbits32(NBIF_STRAP(nbif, i, 2), 0,
				 NBIF_STRAP2_AER_EN | NBIF_STRAP2_ACS_EN);
		smn_clrsetbits32(NBIF_STRAP(nbif, i, 4), 0, NBIF_STRAP4_FLR_EN);
	}
}

/* The IOHC sends DMA to DRAM only below these limits. */
static void init_top_of_memory(void)
{
	const uint64_t tom2 = get_top_of_mem_above_4gb();

	pci_write_config32(SOC_GNB_DEV, NB_TOP_OF_DRAM_SLOT1, get_top_of_mem_below_4gb());
	if (!tom2)
		return;

	smn_write32(NB_UPPER_TOP_OF_DRAM2, tom2 >> 32);
	smn_write32(NB_LOWER_TOP_OF_DRAM2, (uint32_t)tom2 | NB_TOP_OF_DRAM2_ENABLE);
}

static void enable_mmio_window(uint32_t reg, uint32_t base)
{
	smn_write32(reg + 4, 0);
	smn_write32(reg, base | IOHC_MMIO_EN);
}

void vermeer_nbio_init(void)
{
	const uint32_t sb_location = smn_read32(SB_LOCATION);

	init_top_of_memory();
	init_interrupt_routing();
	init_internal_devices(DEV_PTR(internal_bridge_7_1), 0, 3);
	init_internal_devices(DEV_PTR(internal_bridge_8_1), 1, 5);
	enable_mmio_window(SMU_BASE_ADDR_LO, SMU_MMIO_BASE);
	enable_mmio_window(IOAPIC_BASE_ADDR_LO, GNB_IO_APIC_ADDR);

	/* The IOMMU stops the SMIs of an FCH that it doesn't know. */
	smn_write32(IOMMU_L1_SB_LOCATION, sb_location);
	smn_write32(IOMMU_L2_SB_LOCATION, sb_location);
}

/* An OS would wait for the link of a visible bridge, or hang on a device that nobody set up. */
void vermeer_hide_unused_bridges(void)
{
	for (size_t i = 0; i < ARRAY_SIZE(routing_table); i++) {
		const unsigned int devfn = routing_table[i].devfn;
		const unsigned int index =
			devfn < PCI_DEVFN(8, 2) ? i : i + IOHC_BRIDGE_CNTL_SATA_GAP;

		if (!is_dev_enabled(pcidev_path_on_root(devfn)))
			smn_clrsetbits32(IOHC_BRIDGE_CNTL(index), 0,
					 IOHC_BRIDGE_CNTL_BRIDGE_DIS |
					 IOHC_BRIDGE_CNTL_CFG_DIS);
	}
}
