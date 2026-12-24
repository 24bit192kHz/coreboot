/* SPDX-License-Identifier: GPL-2.0-only */

#include <acpi/acpi.h>
DefinitionBlock (
	"dsdt.aml",
	"DSDT",
	ACPI_DSDT_REV_2,
	OEM_ID,
	ACPI_TABLE_CREATOR,
	0x00010001
)
{
	#include <acpi/dsdt_top.asl>
	#include <soc.asl>
#if CONFIG(B550_DUAL)
	#include "dual/gsa1.asl"
#endif
}
