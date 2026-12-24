/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/lpc.h>
#include <bootblock_common.h>

void bootblock_mainboard_early_init(void)
{
	/* IT8688E */
	lpc_enable_sio_decode(LPC_SELECT_SIO_2E2F);
}
