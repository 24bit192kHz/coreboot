/* SPDX-License-Identifier: GPL-2.0-only */

#include <acpi/acpigen_pci.h>
#include <amdblocks/acpi.h>
#include <amdblocks/data_fabric.h>
#include <amdblocks/root_complex.h>
#include <amdblocks/smu.h>
#include <console/console.h>
#include <cpu/amd/mtrr.h>
#include <device/device.h>
#include <device/pci.h>
#include <device/pci_ops.h>
#include <soc/dxio.h>
#include <soc/nbio.h>
#include <soc/pci_windows.h>
#include <soc/southbridge.h>
#include <static.h>
#include <types.h>
#include "chip.h"

#define SUBSYSTEM_ID_W		0x4c

/* Arguments of SMC_MSG_USB_CONFIG: a register (SMN), a mask, a value and what it belongs to */
#define USB_PORT_COUNT		0x16d80130
#define  USB2_PORT_COUNT_MASK	0xf
#define USB_CONFIG_CONTROLLER	0x01000001
#define USB_CONFIG_DONE		0xc0000001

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

static void init_usb(const struct soc_amd_vermeer_config *config)
{
	struct smu_payload ports = { .msg = {
		USB_PORT_COUNT, USB2_PORT_COUNT_MASK, config->usb2_port_count, USB_CONFIG_CONTROLLER
	} };
	struct smu_payload done = { .msg = { 0, 0, 0, USB_CONFIG_DONE } };
	struct smu_payload none = { 0 };

	if ((config->usb2_port_count &&
	     send_smu_message(SMC_MSG_USB_CONFIG, &ports) != CB_SUCCESS) ||
	    send_smu_message(SMC_MSG_USB_CONFIG, &done) != CB_SUCCESS ||
	    send_smu_message(SMC_MSG_USB_INIT, &none) != CB_SUCCESS)
		printk(BIOS_ERR, "The SMU didn't set up the USB controller\n");
}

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
	init_usb(config);
	fch_init(chip_info);
}

/* The usual subsystem ID register of the internal devices is read-only. */
static void set_subsystem_id(const struct device *dev)
{
	if (is_dev_enabled(dev) && dev->subsystem_vendor)
		pci_write_config32(dev, SUBSYSTEM_ID_W,
				   dev->subsystem_device << 16 | dev->subsystem_vendor);
}

static void soc_final(void *chip_info)
{
	set_subsystem_id(DEV_PTR(xhci));
	set_subsystem_id(DEV_PTR(hda));
	vermeer_speed_up_chipset_link();
	vermeer_hide_unused_bridges();
}

struct chip_operations soc_amd_vermeer_ops = {
	.name = "AMD Vermeer SoC",
	.init = soc_init,
	.final = soc_final,
};
