/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/lpc.h>
#include <bootblock_common.h>
#include "dual/dual.h"

void bootblock_mainboard_early_init(void)
{
	/* IT8688E */
	lpc_enable_sio_decode(LPC_SELECT_SIO_2E2F);
}

void bootblock_mainboard_init(void)
{
	if (!CONFIG(B550_DUAL))
		return;

	print_previous_post_codes();
	hang_guard_start();
	start_watch_answer();
}
