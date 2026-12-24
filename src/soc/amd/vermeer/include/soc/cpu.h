/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef AMD_VERMEER_CPU_H
#define AMD_VERMEER_CPU_H

#define VERMEER_B0_CPUID	CPUID_FROM_FMS(0x19, 0x21, 0)

void vermeer_start_power_management(void);
void vermeer_init_cppc(void);
void vermeer_init_mca(void);

#endif /* AMD_VERMEER_CPU_H */
