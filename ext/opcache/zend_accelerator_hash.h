/*
   +----------------------------------------------------------------------+
   | Zend OPcache                                                         |
   +----------------------------------------------------------------------+
   | Copyright © The PHP Group and Contributors.                          |
   +----------------------------------------------------------------------+
   | This source file is subject to the Modified BSD License that is      |
   | bundled with this package in the file LICENSE, and is available      |
   | through the World Wide Web at <https://www.php.net/license/>.        |
   |                                                                      |
   | SPDX-License-Identifier: BSD-3-Clause                                |
   +----------------------------------------------------------------------+
   | Authors: Andi Gutmans <andi@php.net>                                 |
   |          Zeev Suraski <zeev@php.net>                                 |
   |          Stanislav Malyshev <stas@zend.com>                          |
   |          Dmitry Stogov <dmitry@php.net>                              |
   +----------------------------------------------------------------------+
*/

#ifndef ZEND_ACCELERATOR_HASH_H
#define ZEND_ACCELERATOR_HASH_H

#include "zend.h"

/*
	zend_accel_hash - is a hash table allocated in shared memory and
	distributed across simultaneously running processes. The hash tables have
	fixed sizen selected during construction by zend_accel_hash_init(). All the
	hash entries are preallocated in the 'hash_entries' array. 'num_entries' is
	initialized by zero and grows when new data is added.
	zend_accel_hash_update() just takes the next entry from 'hash_entries'
	array and puts it into appropriate place of 'hash_table'.
	Hash collisions are resolved by separate chaining with linked lists,
	however, entries are still taken from the same 'hash_entries' array.
	'key' and 'data' passed to zend_accel_hash_update() must be already
	allocated in shared memory. Few keys may be resolved to the same data.
	using indirect entries, whose data is a tagged pointer to another entry.
	The pointer and its kind are published together because readers do not
	take the writer lock. Entries and scripts remain allocated until restart.
	zend_accel_hash_update() requires exclusive lock, however,
	zend_accel_hash_find() does not.
*/

typedef struct _zend_accel_hash_entry zend_accel_hash_entry;

struct _zend_accel_hash_entry {
	zend_ulong             hash_value;
	zend_string           *key;
	/* Immutable after the entry is published, until zend_accel_hash_clean()
	 * reuses all entries during an OPcache restart (when no readers remain). */
	zend_accel_hash_entry *next;
	/* Tagged pointer: bit 0 selects an indirect entry; otherwise a script. */
	atomic_uintptr_t       data;
};

#define ZEND_ACCEL_HASH_INDIRECT ((uintptr_t) 1)

static zend_always_inline zend_accel_hash_entry *zend_accel_hash_load_entry(const atomic_uintptr_t *ptr)
{
	return (zend_accel_hash_entry *)atomic_load_explicit(ptr, memory_order_acquire);
}

static zend_always_inline void zend_accel_hash_store_entry(atomic_uintptr_t *ptr, zend_accel_hash_entry *value)
{
	atomic_store_explicit(ptr, (uintptr_t)value, memory_order_release);
}

static zend_always_inline uintptr_t zend_accel_hash_load_data(const zend_accel_hash_entry *entry)
{
	return atomic_load_explicit(&entry->data, memory_order_acquire);
}

static zend_always_inline void zend_accel_hash_store_data(zend_accel_hash_entry *entry, uintptr_t value)
{
	atomic_store_explicit(&entry->data, value, memory_order_release);
}

static zend_always_inline zend_accel_hash_entry *zend_accel_hash_indirect_target(uintptr_t data)
{
	ZEND_ASSERT(data & ZEND_ACCEL_HASH_INDIRECT);
	return (zend_accel_hash_entry *)(data & ~ZEND_ACCEL_HASH_INDIRECT);
}

/* An entry returned by find_entry() can become indirect before the caller
 * uses it. Resolve each atomically loaded value, including newly formed chains. */
static zend_always_inline void *zend_accel_hash_entry_data(const zend_accel_hash_entry *entry)
{
	while (1) {
		uintptr_t data = zend_accel_hash_load_data(entry);
		if (!(data & ZEND_ACCEL_HASH_INDIRECT)) {
			return (void *)data;
		}
		entry = zend_accel_hash_indirect_target(data);
	}
}

/* Enumerators need the kind and data from the same snapshot. */
static zend_always_inline void *zend_accel_hash_direct_data(const zend_accel_hash_entry *entry)
{
	uintptr_t data = zend_accel_hash_load_data(entry);
	return (data & ZEND_ACCEL_HASH_INDIRECT) ? NULL : (void *)data;
}

typedef struct _zend_accel_hash {
	/* Bucket heads are untagged entry addresses. */
	atomic_uintptr_t       *hash_table;
	zend_accel_hash_entry  *hash_entries;
	uint32_t               num_entries;
	uint32_t               max_num_entries;
	uint32_t               num_direct_entries;
	uint32_t               max_direct_entries;
} zend_accel_hash;

BEGIN_EXTERN_C()

void zend_accel_hash_init(zend_accel_hash *accel_hash, uint32_t hash_size);
void zend_accel_hash_clean(zend_accel_hash *accel_hash);

zend_accel_hash_entry* zend_accel_hash_update(
		zend_accel_hash        *accel_hash,
		zend_string            *key,
		bool                   indirect,
		void                   *data);

void* zend_accel_hash_find(
		const zend_accel_hash        *accel_hash,
		zend_string            *key);

zend_accel_hash_entry* zend_accel_hash_find_entry(
		const zend_accel_hash        *accel_hash,
		zend_string            *key);

/* Whether there is no room left for scripts (direct entries) */
static inline bool zend_accel_hash_is_full(const zend_accel_hash *accel_hash)
{
	return accel_hash->num_direct_entries >= accel_hash->max_direct_entries
		|| accel_hash->num_entries >= accel_hash->max_num_entries;
}

static inline uint32_t zend_accel_hash_num_indirect_entries(const zend_accel_hash *accel_hash)
{
	return accel_hash->num_entries - accel_hash->num_direct_entries;
}

static inline uint32_t zend_accel_hash_max_indirect_entries(const zend_accel_hash *accel_hash)
{
	return accel_hash->max_num_entries - accel_hash->max_direct_entries;
}

/* Whether there is no room left for additional keys (indirect entries). These
 * have their own limit so that they cannot use up the room for scripts. */
static inline bool zend_accel_hash_is_indirect_full(const zend_accel_hash *accel_hash)
{
	return zend_accel_hash_num_indirect_entries(accel_hash) >= zend_accel_hash_max_indirect_entries(accel_hash);
}

END_EXTERN_C()

#endif /* ZEND_ACCELERATOR_HASH_H */
