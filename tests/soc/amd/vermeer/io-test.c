/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/data_fabric.h>
#include <amdblocks/ioapic.h>
#include <amdblocks/root_complex.h>
#include <device/pci.h>
#include <tests/test.h>

DEVTREE_CONST struct device dev_root;
static struct bus bus;
static struct device domain = { .upstream = &bus, .path.type = DEVICE_PATH_DOMAIN };
static struct device df = { .upstream = &bus, .path.pci.devfn = PCI_DEVFN(DF_DEV, 0) };
static uint32_t cfg_map[DF_PCI_CFG_MAP_COUNT];

struct device *pcidev_on_root(uint8_t dev, uint8_t fn)
{
	assert_int_equal(dev, DF_DEV);
	assert_int_equal(fn, 0);
	return &df;
}

void __noreturn pcidev_die(void)
{
	fail_msg("Data Fabric device missing");
	__builtin_unreachable();
}

uint32_t pci_s_read_config32(pci_devfn_t dev, uint16_t reg)
{
	assert_int_equal(dev, PCI_DEV(0, DF_DEV, 0));
	assert_true(IS_ALIGNED(reg, sizeof(uint32_t)));
	assert_in_range(reg, DF_PCI_CFG_MAP(0), DF_PCI_CFG_MAP(ARRAY_SIZE(cfg_map) - 1));
	return cfg_map[(reg - DF_PCI_CFG_MAP(0)) / sizeof(uint32_t)];
}

static void test_iohc(void **state)
{
	size_t count;
	const struct domain_iohc_info *iohc = get_iohc_info(&count);

	assert_int_equal(count, 1);
	assert_int_equal(iohc[0].fabric_id, 4);
	assert_int_equal(get_iohc_fabric_id(&domain), 4);
	assert_int_equal(get_iohc_misc_smn_base(&domain), 0x13e10000);
}

static void test_pci_bus_numbers(void **state)
{
	uint8_t segment, first, last;

	/* Skip disabled, read-only and foreign destinations. */
	cfg_map[0] = 0x00000040;
	cfg_map[1] = 0x3f000041;
	cfg_map[2] = 0x3f0000a3;
	assert_int_equal(data_fabric_get_pci_bus_numbers(&domain, &segment, &first, &last),
			 CB_ERR);

	/* PCI configuration map observed on a Ryzen 9 5950X. */
	cfg_map[3] = 0xff000043;
	assert_int_equal(data_fabric_get_pci_bus_numbers(&domain, &segment, &first, &last),
			 CB_SUCCESS);
	assert_int_equal(segment, 0);
	assert_int_equal(first, 0);
	assert_int_equal(last, 255);
}

static void check_mmio_reg(uint32_t offset, uint64_t mask, uint64_t size, unsigned long idx)
{
	size_t count;
	const struct non_pci_mmio_reg *regs = get_iohc_non_pci_mmio_regs(&count);

	assert_int_equal(count, 3);
	for (size_t i = 0; i < count; i++) {
		if (regs[i].iohc_misc_offset != offset)
			continue;
		assert_int_equal(regs[i].mask, mask);
		assert_int_equal(regs[i].size, size);
		assert_int_equal(regs[i].res_idx, idx);
		return;
	}
	fail_msg("Missing IOHC MMIO register at offset %#x", offset);
}

static void test_non_pci_mmio(void **state)
{
	check_mmio_reg(0x2e0, 0xfffffff00000ull, 1 * MiB, NON_PCI_RES_IDX_AUTO);
	check_mmio_reg(0x2e8, 0xfffffff00000ull, 1 * MiB, NON_PCI_RES_IDX_AUTO);
	check_mmio_reg(0x2f0, 0xffffffffff00ull, 4 * KiB, IOMMU_IOAPIC_IDX);
}

int main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(test_iohc),
		cmocka_unit_test(test_pci_bus_numbers),
		cmocka_unit_test(test_non_pci_mmio),
	};
	return cb_run_group_tests(tests, NULL, NULL);
}
