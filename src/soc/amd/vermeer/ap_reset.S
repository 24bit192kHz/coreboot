/* SPDX-License-Identifier: GPL-2.0-only */

#include "ap_reset.h"

/*
 * An AP leaves reset in real mode, 16 bytes below the end of a 64 KiB code segment. mp.c
 * copies this code to the end of that segment. It loads the MSRs that make low memory
 * accessible and enters the SIPI vector of mp_init.
 */
#define IP(symbol)	(0x10000 - (ap_reset_code_end - symbol))

	.section .data.ap_reset_code, "aw", @progbits
	.code16

	.global ap_reset_code
ap_reset_code:
	.global ap_reset_msrs
ap_reset_msrs:
	.fill	AP_RESET_MSR_COUNT * 12, 1, 0

load_msrs:
	movw	$IP(ap_reset_msrs), %si
1:
	movl	%cs:0(%si), %ecx
	movl	%cs:4(%si), %eax
	movl	%cs:8(%si), %edx
	wrmsr
	addw	$12, %si
	cmpw	$IP(load_msrs), %si
	jne	1b

	ljmp	$(SIPI_VECTOR_BASE >> 4), $0

	.balign	16
	jmp	load_msrs	/* reset vector */
	.balign	16
	.global ap_reset_code_end
ap_reset_code_end:
