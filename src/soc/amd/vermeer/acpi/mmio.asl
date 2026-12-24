/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/acpimmio_map.h>
#include <soc/gpio.h>

/*
 * Don't describe the I2C controllers and their power switches here. An OS switches off what it
 * has no driver for, and they stay off when the system is off. The vendor firmware, which uses
 * them to reach the voltage controller, hangs then.
 */

Device (GPIO)
{
	Name (_HID, GPIO_DEVICE_NAME)
	Name (_CID, GPIO_DEVICE_NAME)
	Name (_UID, 0)
	Name (_DDN, GPIO_DEVICE_DESC)

	Method (_CRS, 0) {
		Local0 = ResourceTemplate() {
			Interrupt (ResourceConsumer, Level, ActiveLow, Shared, , , IRQR) { 0 }
			Memory32Fixed (ReadWrite, ACPIMMIO_GPIO0_BASE, 0x400)
		}
		CreateDWordField (Local0, IRQR._INT, IRQN)
		If (PICM) {
			IRQN = IGPI
		} Else {
			IRQN = PGPI
		}
		Return (Local0)
	}
}
