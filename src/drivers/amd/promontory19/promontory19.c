/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * The AMD A520 and B550 chipsets (Promontory 19) run on firmware in the USB controller's 8051
 * processor. They cannot store it, so the host has to load it after every reset.
 *
 * The names of the registers for loading it are those of
 * https://github.com/cyrozap/asmedia-xhc-re. The registers for the ports are not public.
 */

#include <amdblocks/psp.h>
#include <commonlib/endian.h>
#include <console/console.h>
#include <device/device.h>
#include <device/mmio.h>
#include <device/pci.h>
#include <device/pci_ids.h>
#include <device/pci_ops.h>
#include <timer.h>
#include <types.h>

/* PCI configuration space */
#define CODE_RAM_ADDR			0xe2
#define CODE_ACCESS			0xef
#define  CODE_ACCESS_WRITE		BIT(7)

/* BAR 0 */
#define USBCMD				0x20
#define  USBCMD_HCRST			BIT(1)
#define USBSTS				0x24
#define  USBSTS_CNR			BIT(11)
#define MMIO_ACCESS_ADDRESS		0x3000
#define MMIO_ACCESS_WRITE_DATA		0x3004
#define MMIO_ACCESS_STATUS		0x3009
#define  MMIO_ACCESS_BUSY		BIT(7)
#define CODE_RAM_WRITE_DATA		0x3010

/* The 8051's own registers, reached through MMIO_ACCESS_* */
#define CPU_MISC			0x500e
#define  CODE_RAM_WRITE_ENABLE		BIT(0)
#define CPU_MODE_NEXT			0x5040
#define  CODE_LOCATION_RAM		BIT(0)
#define  CLOCK_DIV_2			BIT(1)
#define CPU_EXEC_CTRL			0x5042
#define  CPU_RESET			BIT(0)

#define TIMEOUT_MS			1000

/* USB port settings. A protected register needs PROTECTION_KEY in its key register first. */
#define PROTECTION_KEY			0x12345678
#define USB_PORT_KEY			0xa520
#define CLOCK_CONFIG_KEY		0xa51c
#define USB_PORT_MASK			0xb522	/* 16 bits */
#define CLOCK_CONFIG			0xc51c
#define  CLOCK_SETUP			BIT(4)
#define USB_PORT_MAP			0xc51e	/* 16 bits */

#define CODE_RAM_SIZE			(128 * KiB)
#define CODE_RAM_BANK			(32 * KiB)

static struct {
	uint32_t signature;
	uint32_t size;		/* of the header and the code */
	uint32_t checksum;	/* sum of the code's bytes */
	uint8_t code[256 * KiB];
} firmware;

static bool chip_idle(uintptr_t bar)
{
	return wait_ms(TIMEOUT_MS, !(read8p(bar + MMIO_ACCESS_STATUS) & MMIO_ACCESS_BUSY));
}

static bool write_chip(uintptr_t bar, uint16_t reg, uint8_t value)
{
	write16p(bar + MMIO_ACCESS_ADDRESS, reg);
	if (!chip_idle(bar))
		return false;
	write8p(bar + MMIO_ACCESS_WRITE_DATA, value);
	return chip_idle(bar);
}

static bool reset_done(uintptr_t bar)
{
	return wait_ms(TIMEOUT_MS, !(read32p(bar + USBCMD) & USBCMD_HCRST));
}

static bool write_chip16(uintptr_t bar, uint16_t reg, uint16_t value)
{
	return write_chip(bar, reg, value & 0xff) && write_chip(bar, reg + 1, value >> 8);
}

static bool unlock(uintptr_t bar, uint16_t key_reg)
{
	return write_chip16(bar, key_reg, PROTECTION_KEY & 0xffff) &&
	       write_chip16(bar, key_reg + 2, PROTECTION_KEY >> 16);
}

/* The vendor firmware's values for the ten USB ports */
static bool enable_usb_ports(uintptr_t bar)
{
	return unlock(bar, USB_PORT_KEY) && write_chip16(bar, USB_PORT_MASK, 0x7ffe) &&
	       unlock(bar, CLOCK_CONFIG_KEY) && write_chip(bar, CLOCK_CONFIG, CLOCK_SETUP) &&
	       unlock(bar, USB_PORT_KEY) && write_chip16(bar, USB_PORT_MAP, 0x03ff);
}

/* The chip has four banks. Each write to the data port fills a word in two of them. */
static bool write_code_ram(struct device *dev, uintptr_t bar)
{
	for (size_t bank = 0; bank < 2; bank++) {
		const uint16_t base = bank * CODE_RAM_BANK;
		const uint8_t *low = firmware.code + bank * 2 * CODE_RAM_BANK;
		const uint8_t *high = low + CODE_RAM_BANK;

		pci_write_config16(dev, CODE_RAM_ADDR, base);
		for (size_t i = 0; i < CODE_RAM_BANK; i += 2) {
			write32p(bar + CODE_RAM_WRITE_DATA,
				 read_le16(high + i) << 16 | read_le16(low + i));
			/* The address moves on when the chip has taken the data. */
			if (!wait_ms(TIMEOUT_MS,
				     pci_read_config16(dev, CODE_RAM_ADDR) != base + i))
				return false;
		}
	}
	return true;
}

static bool load_firmware(struct device *dev, uintptr_t bar)
{
	if (!write_chip(bar, CPU_MODE_NEXT, CLOCK_DIV_2) ||
	    !write_chip(bar, CPU_EXEC_CTRL, CPU_RESET) || !reset_done(bar))
		return false;

	pci_write_config8(dev, CODE_ACCESS, CODE_ACCESS_WRITE);
	const bool written = write_chip(bar, CPU_MISC, CODE_RAM_WRITE_ENABLE) &&
			     write_code_ram(dev, bar) &&
			     write_chip(bar, CPU_MODE_NEXT, CLOCK_DIV_2 | CODE_LOCATION_RAM);
	pci_write_config8(dev, CODE_ACCESS, 0);
	write_chip(bar, CPU_MISC, 0);

	return written && reset_done(bar) &&
	       wait_ms(TIMEOUT_MS, !(read32p(bar + USBSTS) & USBSTS_CNR));
}

static bool read_firmware(void)
{
	const size_t header = offsetof(typeof(firmware), code);
	const size_t size = efs_read_promontory_fw(&firmware);
	uint32_t sum = 0;

	if (size <= header || size > header + CODE_RAM_SIZE)
		return false;
	for (size_t i = 0; i < size - header; i++)
		sum += firmware.code[i];
	return sum == firmware.checksum;
}

static void promontory19_init(struct device *dev)
{
	const struct resource *res = probe_resource(dev, PCI_BASE_ADDRESS_0);
	struct stopwatch sw;

	if (!res || !read_firmware()) {
		printk(BIOS_ERR, "%s: no firmware for the chipset\n", dev_path(dev));
		return;
	}

	stopwatch_init(&sw);
	const bool ok = enable_usb_ports(res->base) && load_firmware(dev, res->base);
	printk(ok ? BIOS_INFO : BIOS_ERR, "%s: chipset firmware %s after %lld ms\n",
	       dev_path(dev), ok ? "runs" : "failed", stopwatch_duration_msecs(&sw));
}

static struct device_operations promontory19_ops = {
	.read_resources		= pci_dev_read_resources,
	.set_resources		= pci_dev_set_resources,
	.enable_resources	= pci_dev_enable_resources,
	.init			= promontory19_init,
	.ops_pci		= &pci_dev_ops_pci,
};

static const unsigned short pci_device_ids[] = {
	PCI_DID_AMD_B550_XHCI,
	0
};

static const struct pci_driver promontory19 __pci_driver = {
	.ops		= &promontory19_ops,
	.vendor		= PCI_VID_AMD,
	.devices	= pci_device_ids,
};
