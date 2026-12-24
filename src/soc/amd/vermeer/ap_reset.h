/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef AMD_VERMEER_AP_RESET_H
#define AMD_VERMEER_AP_RESET_H

/* MSRs that an AP loads in ap_reset.S, 12 bytes each: number, low half, high half */
#define AP_RESET_MSR_COUNT	5

/* mp_init puts its SIPI vector at SMM_DEFAULT_BASE. */
#define SIPI_VECTOR_BASE	0x30000

#endif /* AMD_VERMEER_AP_RESET_H */
