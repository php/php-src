/*
   +----------------------------------------------------------------------+
   | Zend JIT                                                             |
   +----------------------------------------------------------------------+
   | Copyright © The PHP Group and Contributors.                          |
   +----------------------------------------------------------------------+
   | This source file is subject to the Modified BSD License that is      |
   | bundled with this package in the file LICENSE, and is available      |
   | through the World Wide Web at <https://www.php.net/license/>.        |
   |                                                                      |
   | SPDX-License-Identifier: BSD-3-Clause                                |
   +----------------------------------------------------------------------+
   | Authors: Dmitry Stogov <dmitry@php.net>                              |
   +----------------------------------------------------------------------+
 */

#include "Zend/zend_portability.h"
#include "Zend/zend_types.h"
#include "TSRM/TSRM.h"
#include "zend_accelerator_debug.h"
#include "zend_jit_tls.h"

#include <stdint.h>
#include <unistd.h>

TSRMLS_CACHE_EXTERN();

/* Above the highest pthread key; rejects garbage from a mismatched thunk format. */
#define ZEND_JIT_TSD_MAX_KEY 1024

/* Thunk format used since dydl 1284 (approx. MacOS 15)
 * https://github.com/apple-oss-distributions/dyld/blob/9307719dd8dc9b385daa412b03cfceb897b2b398/libdyld/ThreadLocalVariables.h#L146 */
struct TLV_Thunkv2
{
	void*        func;
	uint32_t     key;
	uint32_t     offset;
};

/* Thunk format used in earlier versions */
struct TLV_Thunkv1
{
	void*       func;
	size_t      key;
	size_t      offset;
};

static void *zend_jit_tlv_thunk(void)
{
	void *thunk;

#if defined(__x86_64__)
	__asm__ __volatile__(
		"leaq __tsrm_ls_cache(%%rip),%0"
		: "=r" (thunk));
#elif defined(__aarch64__)
	__asm__ __volatile__(
		"adrp %0, __tsrm_ls_cache@TLVPPAGE\n\t"
		"ldr %0, [%0, __tsrm_ls_cache@TLVPPAGEOFF]"
		: "=r" (thunk));
#else
# error "Unsupported architecture"
#endif

	return thunk;
}

static char *zend_jit_tsd_load(size_t slot_offset)
{
	char *value;

#if defined(__x86_64__)
	__asm__ __volatile__(
		"movq %%gs:(%1), %0"
		: "=r" (value)
		: "r" (slot_offset));
#elif defined(__aarch64__)
	__asm__ __volatile__(
		"mrs %0, tpidrro_el0\n\t"
		"and %0, %0, #0xfffffffffffffff8\n\t"
		"ldr %0, [%0, %1]"
		: "=&r" (value)
		: "r" (slot_offset));
#endif

	return value;
}

static bool zend_jit_try_tlv(
	void *addr,
	size_t key,
	size_t offset,
	size_t *module_index,
	size_t *module_offset
) {
	if (key >= ZEND_JIT_TSD_MAX_KEY
	 || zend_jit_tsrm_ls_cache_address(0, key * sizeof(void*), offset) != addr) {
		return false;
	}

	*module_index = key * sizeof(void*);
	*module_offset = offset;
	return true;
}

zend_result zend_jit_resolve_tsrm_ls_cache_offsets(
	size_t *tcb_offset,
	size_t *module_index,
	size_t *module_offset
) {
	/* Accessing the variable allocates the TLS block; it must happen before the TSD slot is read. */
	void *addr = &_tsrm_ls_cache;
	__asm__ __volatile__("" : : "r" (addr) : "memory");

	/* macOS has no static TLS. */
	*tcb_offset = 0;

	/* The thunk format is detected by checking which one yields the variable's address. */
	void *thunk = zend_jit_tlv_thunk();
	struct TLV_Thunkv2 *v2 = thunk;
	struct TLV_Thunkv1 *v1 = thunk;

	if (zend_jit_try_tlv(addr, v2->key, v2->offset, module_index, module_offset)
	 || zend_jit_try_tlv(addr, v1->key, v1->offset, module_index, module_offset)) {
		return SUCCESS;
	}

	return FAILURE;
}

void *zend_jit_tsrm_ls_cache_address(
	size_t tcb_offset,
	size_t module_index,
	size_t module_offset
) {
	if (module_index == (size_t)-1 || module_offset == (size_t)-1) {
		return NULL;
	}

	char *base = zend_jit_tsd_load(module_index);
	return base ? base + module_offset : NULL;
}
