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

#include "ZendAccelerator.h"
#include "zend_accelerator_hash.h"
#include "zend_hash.h"
#include "zend_shared_alloc.h"

/* Generated on an Octa-ALPHA 300MHz CPU & 2.5GB RAM monster */
static const uint32_t prime_numbers[] =
	{5, 11, 19, 53, 107, 223, 463, 983, 1979, 3907, 7963, 16229, 32531, 65407, 130987, 262237, 524521, 1048793 };
static const uint32_t num_prime_numbers = sizeof(prime_numbers) / sizeof(uint32_t);

void zend_accel_hash_clean(zend_accel_hash *accel_hash)
{
	accel_hash->num_entries = 0;
	accel_hash->num_direct_entries = 0;
	memset((uintptr_t *)accel_hash->hash_table, 0, sizeof(*accel_hash->hash_table)*accel_hash->max_num_entries);
}

void zend_accel_hash_init(zend_accel_hash *accel_hash, uint32_t hash_size)
{
	uint32_t i;

	for (i=0; i<num_prime_numbers; i++) {
		if (hash_size <= prime_numbers[i]) {
			hash_size = prime_numbers[i];
			break;
		}
	}

	accel_hash->num_entries = 0;
	accel_hash->num_direct_entries = 0;
	accel_hash->max_direct_entries = hash_size;
	/* scripts and additional keys each get hash_size entries */
	accel_hash->max_num_entries = hash_size * 2;

	/* set up hash pointers table */
	accel_hash->hash_table = zend_shared_alloc(sizeof(*accel_hash->hash_table)*accel_hash->max_num_entries);
	if (!accel_hash->hash_table) {
		zend_accel_error_noreturn(ACCEL_LOG_FATAL, "Insufficient shared memory!");
		return;
	}

	/* set up hash values table */
	accel_hash->hash_entries = zend_shared_alloc(sizeof(zend_accel_hash_entry)*accel_hash->max_num_entries);
	if (!accel_hash->hash_entries) {
		zend_accel_error_noreturn(ACCEL_LOG_FATAL, "Insufficient shared memory!");
		return;
	}
	memset((uintptr_t *)accel_hash->hash_table, 0, sizeof(*accel_hash->hash_table)*accel_hash->max_num_entries);
}

/* Returns NULL if there is no room left for this kind of entry
 * Returns pointer the actual hash entry on success
 * key needs to be already allocated as it is not copied
 */
zend_accel_hash_entry* zend_accel_hash_update(zend_accel_hash *accel_hash, zend_string *key, bool indirect, void *data)
{
	zend_ulong hash_value;
	zend_ulong index;
	zend_accel_hash_entry *entry;
	zend_accel_hash_entry *indirect_bucket = NULL;

	ZEND_ASSERT(data != NULL && !((uintptr_t)data & ZEND_ACCEL_HASH_INDIRECT));
	if (indirect) {
		uintptr_t target;
		indirect_bucket = (zend_accel_hash_entry*)data;
		while ((target = zend_accel_hash_load_data(indirect_bucket)) & ZEND_ACCEL_HASH_INDIRECT) {
			indirect_bucket = zend_accel_hash_indirect_target(target);
		}
	}

	hash_value = zend_string_hash_val(key);
#ifndef ZEND_WIN32
	hash_value ^= ZCG(root_hash);
#endif
	index = hash_value % accel_hash->max_num_entries;

	/* try to see if the element already exists in the hash */
	entry = zend_accel_hash_load_entry(&accel_hash->hash_table[index]);
	while (entry) {
		if (entry->hash_value == hash_value
		 && zend_string_equals(entry->key, key)) {
			uintptr_t old_data = zend_accel_hash_load_data(entry);

			if (indirect_bucket) {
				/* The target was resolved under the writer lock. Do not create
				 * a self-reference when an existing alias resolves back to us. */
				if (indirect_bucket != entry) {
					if (!(old_data & ZEND_ACCEL_HASH_INDIRECT)) {
						accel_hash->num_direct_entries--;
					}
					zend_accel_hash_store_data(entry,
						(uintptr_t)indirect_bucket | ZEND_ACCEL_HASH_INDIRECT);
				}
			} else {
				zend_accel_hash_entry *target = entry;
				while (old_data & ZEND_ACCEL_HASH_INDIRECT) {
					target = zend_accel_hash_indirect_target(old_data);
					old_data = zend_accel_hash_load_data(target);
				}
				zend_accel_hash_store_data(target, (uintptr_t)data);
			}
			return entry;
		}
		entry = entry->next;
	}

	/* Does not exist, add a new entry */
	if (indirect ? zend_accel_hash_is_indirect_full(accel_hash) : zend_accel_hash_is_full(accel_hash)) {
		return NULL;
	}

	entry = &accel_hash->hash_entries[accel_hash->num_entries++];
	if (indirect) {
		entry->data = (uintptr_t)indirect_bucket | ZEND_ACCEL_HASH_INDIRECT;
	} else {
		accel_hash->num_direct_entries++;
		entry->data = (uintptr_t)data;
	}
	entry->hash_value = hash_value;
	entry->key = key;
	entry->next = zend_accel_hash_load_entry(&accel_hash->hash_table[index]);
	/* Publish only after both the entry and its referenced data are ready. */
	zend_accel_hash_store_entry(&accel_hash->hash_table[index], entry);
	return entry;
}

static zend_always_inline void* zend_accel_hash_find_ex(const zend_accel_hash *accel_hash, zend_string *key, bool data)
{
	zend_ulong index;
	zend_accel_hash_entry *entry;
	zend_ulong hash_value;

	hash_value = zend_string_hash_val(key);
#ifndef ZEND_WIN32
	hash_value ^= ZCG(root_hash);
#endif
	index = hash_value % accel_hash->max_num_entries;

	entry = zend_accel_hash_load_entry(&accel_hash->hash_table[index]);
	while (entry) {
		if (entry->hash_value == hash_value
		 && zend_string_equals(entry->key, key)) {
			uintptr_t value;
			while ((value = zend_accel_hash_load_data(entry)) & ZEND_ACCEL_HASH_INDIRECT) {
				entry = zend_accel_hash_indirect_target(value);
			}
			return data ? (void *)value : entry;
		}
		entry = entry->next;
	}
	return NULL;
}

/* Returns the data associated with key on success
 * Returns NULL if data doesn't exist
 */
void* zend_accel_hash_find(const zend_accel_hash *accel_hash, zend_string *key)
{
	return zend_accel_hash_find_ex(accel_hash, key, true);
}

/* Returns the hash entry associated with key on success
 * Returns NULL if it doesn't exist
 */
zend_accel_hash_entry* zend_accel_hash_find_entry(const zend_accel_hash *accel_hash, zend_string *key)
{
	return (zend_accel_hash_entry *)zend_accel_hash_find_ex(accel_hash, key, false);
}
