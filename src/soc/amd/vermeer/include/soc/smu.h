/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef AMD_VERMEER_SMU_H
#define AMD_VERMEER_SMU_H

#include <types.h>

/* SMU mailbox register offsets in SMN */
#define SMN_SMU_MESG_ID		0x3b10530
#define SMN_SMU_MESG_RESP	0x3b1057c
#define SMN_SMU_MESG_ARGS_BASE	0x3b109c4

#define SMU_NUM_ARGS		6

enum smu_message_id {
	SMC_MSG_DXIO_REQUEST = 0x08,
};

/* Called by the common SMI handler to enter S5 */
void smu_sx_entry(void);

#endif /* AMD_VERMEER_SMU_H */
