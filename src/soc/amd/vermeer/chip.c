/* SPDX-License-Identifier: GPL-2.0-only */

#include <acpi/acpigen_pci.h>
#include <amdblocks/acpi.h>
#include <amdblocks/data_fabric.h>
#include <amdblocks/root_complex.h>
#include <console/console.h>
#include <cpu/amd/mtrr.h>
#include <device/device.h>
#include <device/pci.h>
#include <soc/dxio.h>
#include <soc/nbio.h>
#include <soc/pci_windows.h>
#include <soc/southbridge.h>
#include <static.h>
#include <types.h>
#include "chip.h"

static const char *soc_acpi_name(const struct device *dev)
{
	if (dev->path.type == DEVICE_PATH_DOMAIN)
		return "PCI0";

	return NULL;
}

struct device_operations vermeer_pci_domain_ops = {
	.read_resources	= amd_pci_domain_read_resources,
	.set_resources	= pci_domain_set_resources,
	.scan_bus	= amd_pci_domain_scan_bus,
	.init		= amd_pci_domain_init,
	.acpi_name	= soc_acpi_name,
	.acpi_fill_ssdt	= amd_pci_domain_fill_ssdt,
};

/* The host bridge has no PCI BARs. */
struct device_operations vermeer_root_complex_operations = {
	.read_resources		= noop_read_resources,
	.set_resources		= noop_set_resources,
	.enable_resources	= pci_dev_enable_resources,
};

static void soc_init(void *chip_info)
{
	const struct soc_amd_vermeer_config *config = chip_info;
	struct device *domain = DEV_PTR(domain_0);

	default_dev_ops_root.write_acpi_tables = soc_acpi_write_tables;

	if (vermeer_init_pci_windows(domain, get_top_of_mem_below_4gb(),
				     config->above_4g_mmio) != CB_SUCCESS)
		printk(BIOS_ERR, "Failed to set up Vermeer PCI windows\n");
	data_fabric_print_mmio_conf();

	vermeer_nbio_init();
	vermeer_train_pcie_links();
	fch_init(chip_info);
}

static void soc_final(void *chip_info)
{
	vermeer_speed_up_chipset_link();
	vermeer_hide_unused_bridges();
}

struct chip_operations soc_amd_vermeer_ops = {
	.name = "AMD Vermeer SoC",
	.init = soc_init,
	.final = soc_final,
};
