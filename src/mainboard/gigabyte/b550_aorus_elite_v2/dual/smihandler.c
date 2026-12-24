/* SPDX-License-Identifier: GPL-2.0-only */

#include <amdblocks/acpi.h>
#include <amdblocks/smm.h>
#include <cpu/amd/amd64_save_state.h>
#include <cpu/x86/smm.h>
#include <types.h>

/*
 * The stock firmware tells programs which sensors the board has: 64 in AL and the request in AH go
 * to the SMI command port, the answer is in RBX and RAX is zero. Linux's it87 driver asks for both
 * numbers when the board vendor is Gigabyte. The answers are those of F20c on this board.
 */
#define APM_CNT_BOARD_ID	0x64

static const struct { uint16_t request; uint32_t id; } board_ids[] = {
	{ 0xb364, 0x60050607 },		/* fans, temperatures, voltages */
	{ 0xb464, 0x0170005f },		/* lights */
};

/* bits in smm_io_trap_offset */
#define IO_TRAP_READ		BIT(0)
#define IO_TRAP_VALID		BIT(1)
#define IO_TRAP_PORT(x)		((uint16_t)((x) >> 16))

int mainboard_smi_apmc(u8 cmd)
{
	if (cmd != APM_CNT_BOARD_ID)
		return 0;

	/* the thread that wrote to the port */
	for (unsigned int core = 0; core < CONFIG_MAX_CPUS; core++) {
		amd64_smm_state_save_area_t *state = smm_get_save_state(core);

		if (!state)
			continue;
		if (!(state->smm_io_trap_offset & IO_TRAP_VALID) ||
		    state->smm_io_trap_offset & IO_TRAP_READ ||
		    IO_TRAP_PORT(state->smm_io_trap_offset) != pm_acpi_smi_cmd_port())
			continue;
		for (size_t i = 0; i < ARRAY_SIZE(board_ids); i++) {
			if ((uint16_t)state->rax != board_ids[i].request)
				continue;
			state->rbx = board_ids[i].id;
			state->rax = 0;
			return 1;
		}
	}
	return 0;
}
