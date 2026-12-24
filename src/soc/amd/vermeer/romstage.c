/* SPDX-License-Identifier: GPL-2.0-only */

#include <cbmem.h>
#include <commonlib/helpers.h>
#include <cpu/amd/mtrr.h>

/* TSEG is at the top of the memory below 4 GiB and aligned to its size. */
uintptr_t cbmem_top_chipset(void)
{
	return ALIGN_DOWN(get_top_of_mem_below_4gb() - CONFIG_SMM_TSEG_SIZE,
			  CONFIG_SMM_TSEG_SIZE);
}
