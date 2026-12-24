/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef AMD_VERMEER_APOB_H
#define AMD_VERMEER_APOB_H

#include <amdblocks/apob_cache.h>
#include <memrange.h>

#define VERMEER_MAX_MODULES	16

struct apob_memory_module {
	uint8_t socket;
	uint8_t channel;
	uint8_t slot;
	uint8_t reserved_03;
	uint8_t present;
	uint8_t reserved_05[15];
	uint8_t spd[512];
} __packed;

/* The Vermeer system memory map has room for 18 descriptors. */
#define VERMEER_MAX_HOLES	18

/* Returns an array of VERMEER_MAX_MODULES entries. */
const struct apob_memory_module *vermeer_get_memory_modules(void);

bool vermeer_get_dram_map(struct memranges *ranges, const struct apob_base_header *apob,
			  size_t capacity, uint64_t tom2);

#endif /* AMD_VERMEER_APOB_H */
