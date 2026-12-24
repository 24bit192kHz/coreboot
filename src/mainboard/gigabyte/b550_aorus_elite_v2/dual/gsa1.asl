/* SPDX-License-Identifier: GPL-2.0-only */

/*
 * SMBus transfers through ACPI under the names that the stock firmware uses. Sensor programs for
 * this board read the memory temperatures and the CPU voltage controller with them. The first
 * argument is the bus: 2 is the FCH's host controller at 0xb00, stock's bus 3 is not offered.
 * Addresses are 8 bit ones. Claiming the ports here also keeps Linux's own driver for the
 * controller away, as under stock, so there is one user of the bus.
 */
Device (GSA1)
{
	Name (_HID, "BOOT0550")
	Name (_STA, 0x0b)

	Mutex (SMLK, 0)
	OperationRegion (SMBI, SystemIO, 0x0b00, 0x10)
	Field (SMBI, ByteAcc, NoLock, Preserve)
	{
		HSTS, 8,	/* 0: busy, 1: done, 2 to 4: errors; written ones clear them */
		Offset (0x02),
		HCNT, 8,	/* 6: start, 4..2: 2 = byte, 3 = word, 1: stop */
		HCMD, 8,
		TXSA, 8,	/* bit 0 = read */
		DAT0, 8,
		DAT1, 8,
	}

	/* control value, address, command, data; returns 1 if the device answered */
	Method (XFER, 4, Serialized)
	{
		Local0 = 4000
		While (HSTS & 0x01) {
			Local0--
			If (Local0 == 0) {
				HCNT = 0x02
				HSTS = 0xff
				Return (0)
			}
			Stall (50)
		}
		HSTS = 0xbf
		TXSA = Arg1
		HCMD = Arg2
		If ((Arg1 & 0x01) == 0) {
			DAT0 = Arg3 & 0xff
			DAT1 = (Arg3 >> 8) & 0xff
		}
		HCNT = Arg0

		Local0 = 4000
		While (Local0) {
			Local1 = HSTS
			If (Local1 & 0x02) {
				HSTS = 0xff
				If (Local1 & 0x1c) {
					Return (0)
				}
				Return (1)
			}
			Local0--
			Stall (50)
		}
		HCNT = 0x02
		HSTS = 0xff
		Return (0)
	}

	/* bus, address, command, data: write a byte, 1 = done */
	Method (SMM2, 4, Serialized)
	{
		If (Arg0 != 2) {
			Return (0)
		}
		Acquire (SMLK, 0xffff)
		Local0 = XFER (0x48, Arg1 & 0xfe, Arg2, Arg3)
		Release (SMLK)
		Return (Local0)
	}

	/* bus, address, command: read a byte, ffff = no answer */
	Method (SMM3, 3, Serialized)
	{
		If (Arg0 != 2) {
			Return (0xffff)
		}
		Acquire (SMLK, 0xffff)
		Local0 = 0xffff
		If (XFER (0x48, Arg1 | 0x01, Arg2, 0)) {
			Local0 = DAT0
		}
		Release (SMLK)
		Return (Local0)
	}

	/* bus, address, command, data: write a word, 1 = done */
	Method (SMM4, 4, Serialized)
	{
		If (Arg0 != 2) {
			Return (0)
		}
		Acquire (SMLK, 0xffff)
		Local0 = XFER (0x4c, Arg1 & 0xfe, Arg2, Arg3)
		Release (SMLK)
		Return (Local0)
	}

	/* bus, address, command: read a word, ffffffff = no answer */
	Method (SMM5, 3, Serialized)
	{
		If (Arg0 != 2) {
			Return (0xffffffff)
		}
		Acquire (SMLK, 0xffff)
		Local0 = 0xffffffff
		If (XFER (0x4c, Arg1 | 0x01, Arg2, 0)) {
			Local0 = (DAT1 << 8) | DAT0
		}
		Release (SMLK)
		Return (Local0)
	}
}
