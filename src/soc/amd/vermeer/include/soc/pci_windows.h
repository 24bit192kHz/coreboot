/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef AMD_VERMEER_PCI_WINDOWS_H
#define AMD_VERMEER_PCI_WINDOWS_H

#include <types.h>

struct device;

enum cb_err vermeer_init_pci_windows(struct device *domain, uint32_t tom, bool above_4g);

#endif /* AMD_VERMEER_PCI_WINDOWS_H */
