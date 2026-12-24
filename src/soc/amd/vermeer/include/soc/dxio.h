/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef AMD_VERMEER_DXIO_H
#define AMD_VERMEER_DXIO_H

#include <gpio.h>
#include <types.h>

/*
 * A PCIe link of the CPU. On AM4, lanes 0-3 go to an M.2 slot, 8-11 to the chipset and 16-31
 * to one or two slots for graphics cards.
 */
struct vermeer_pcie_port {
	uint8_t first_lane;
	uint8_t last_lane;
	uint8_t devfn;		/* root port */
	gpio_t reset_gpio;	/* low holds the device in reset */
	bool chipset;
};

/* Implemented by the mainboard */
const struct vermeer_pcie_port *mainboard_get_pcie_ports(size_t *count);

void vermeer_train_pcie_links(void);
/* The chipset's link starts at Gen1. It can be faster once the chipset has its firmware. */
void vermeer_speed_up_chipset_link(void);

#endif /* AMD_VERMEER_DXIO_H */
