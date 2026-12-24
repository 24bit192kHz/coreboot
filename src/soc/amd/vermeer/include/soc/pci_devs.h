/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef AMD_VERMEER_PCI_DEVS_H
#define AMD_VERMEER_PCI_DEVS_H

#include <amdblocks/pci_devs.h>
#include <device/pci_def.h>

#define SOC_GNB_DEV		_SOC_DEV(0, 0)
#define SMBUS_DEVFN		PCI_DEVFN(0x14, 0)
#define SOC_LPC_DEV		_SOC_DEV(0x14, 3)
#define DF_DEV			0x18

#endif /* AMD_VERMEER_PCI_DEVS_H */
