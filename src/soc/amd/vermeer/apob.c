/* SPDX-License-Identifier: GPL-2.0-only */

#include <commonlib/helpers.h>
#include <soc/apob.h>
#include <types.h>

#define APOB_MEMORY_GROUP	1
#define APOB_MEMORY_MODULES	17
#define APOB_FABRIC_GROUP	9
#define APOB_SYSTEM_MEMORY_MAP	9

struct apob_entry {
	uint32_t group;
	uint32_t type;
	uint32_t instance;
	uint32_t size;
	uint8_t hmac[0x20];
} __packed;

struct memory_modules {
	struct apob_entry header;
	uint32_t version;
	struct apob_memory_module modules[VERMEER_MAX_MODULES];
} __packed;

struct memory_hole {
	uint64_t base;
	uint64_t size;
	uint32_t type;
	uint32_t reserved;
} __packed;

struct system_memory_map {
	struct apob_entry header;
	uint64_t top;
	uint32_t count;
	uint32_t padding;
	struct memory_hole holes[];
} __packed;

static const void *find_entry(const struct apob_base_header *apob, size_t capacity,
			      uint32_t group, uint32_t type)
{
	if (capacity < sizeof(*apob) || apob->signature != APOB_SIGNATURE ||
	    apob->size > capacity || apob->offset_of_first_entry < sizeof(*apob))
		return NULL;

	size_t offset = apob->offset_of_first_entry;
	while (offset < apob->size && apob->size - offset >= sizeof(struct apob_entry)) {
		const struct apob_entry *entry = (const void *)((const uint8_t *)apob + offset);

		if (entry->size < sizeof(*entry) || entry->size > apob->size - offset)
			return NULL;

		if (entry->group == group && entry->type == type)
			return entry;

		offset += entry->size;
	}

	return NULL;
}

const struct apob_memory_module *vermeer_get_memory_modules(void)
{
	const void *apob = (const void *)(uintptr_t)CONFIG_PSP_APOB_DRAM_ADDRESS;
	const struct memory_modules *modules = find_entry(apob, CONFIG_PSP_APOB_DRAM_SIZE,
							  APOB_MEMORY_GROUP,
							  APOB_MEMORY_MODULES);

	return modules && modules->header.size == sizeof(*modules) ? modules->modules : NULL;
}

/* The PSP and SMU can retain parts of DRAM below TOP_MEM2 after boot. */
bool vermeer_get_dram_map(struct memranges *ranges, const struct apob_base_header *apob,
			  size_t capacity, uint64_t tom2)
{
	const uint64_t start = 4ULL * GiB;
	const struct system_memory_map *map = find_entry(apob, capacity, APOB_FABRIC_GROUP,
							 APOB_SYSTEM_MEMORY_MAP);

	if (!map || map->header.size < sizeof(*map) || map->count > VERMEER_MAX_HOLES ||
	    map->count > (map->header.size - sizeof(*map)) / sizeof(*map->holes))
		return false;

	const uint64_t top = MIN(tom2, map->top);
	if (top <= start || !IS_ALIGNED(top, 4 * KiB))
		return false;

	for (size_t i = 0; i < map->count; i++) {
		if (map->holes[i].size > UINT64_MAX - map->holes[i].base)
			return false;
	}

	/* Insert reservations last so overlapping or unordered holes remain reserved. */
	memranges_insert(ranges, start, top - start, 0);
	for (size_t i = 0; i < map->count; i++) {
		const struct memory_hole *hole = &map->holes[i];
		const uint64_t base = MAX(start, hole->base);
		const uint64_t end = MIN(top, hole->base + hole->size);

		if (base < end)
			memranges_insert(ranges, base, end - base, IORESOURCE_RESERVE);
	}

	return true;
}
