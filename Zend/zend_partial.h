/*
   +----------------------------------------------------------------------+
   | Zend Engine                                                          |
   +----------------------------------------------------------------------+
   | Copyright © Zend Technologies Ltd., a subsidiary company of          |
   |     Perforce Software, Inc., and Contributors.                       |
   +----------------------------------------------------------------------+
   | This source file is subject to the Modified BSD License that is      |
   | bundled with this package in the file LICENSE, and is available      |
   | through the World Wide Web at <https://www.php.net/license/>.        |
   |                                                                      |
   | SPDX-License-Identifier: BSD-3-Clause                                |
   +----------------------------------------------------------------------+
   | Authors: Arnaud Le Blanc <arnaud.lb@gmail.com>                       |
   +----------------------------------------------------------------------+
*/
#ifndef ZEND_PARTIAL_H
#define ZEND_PARTIAL_H

#include "zend_compile.h"

BEGIN_EXTERN_C()

#define ZEND_PARTIAL_USES_VARIADIC_PLACEHOLDER (1<<0)
/* Whether the PFA is cacheable in SHM. This flag is set only when the op_array that declares the PFA is itself in SHM,
 * for two reasons: Avoids SHM churn, and ensures that the PFA cache key is unique. */
#define ZEND_PARTIAL_CACHEABLE_IN_SHM          (1<<1)
#define ZEND_PARTIAL_FLAGS                     (ZEND_PARTIAL_USES_VARIADIC_PLACEHOLDER|ZEND_PARTIAL_CACHEABLE_IN_SHM)

/* Whether the called function's identity is stable enough to be used as a
 * (part of a) PFA cache key.
 *
 * For user functions the opcodes pointer is shared by all closures wrapping
 * the same function. For internal functions resolved from the function table
 * the pointer is persistent. However, closures wrapping internal functions
 * (including fake closures) as well as call trampolines embed a copy of the
 * zend_function whose lifetime is limited to the closure or the call: the
 * pointer must not be used as a key, as another closure or trampoline may be
 * allocated at the same address later on. */
static zend_always_inline bool zend_pfa_function_is_cacheable(const zend_function *function)
{
	return function->type == ZEND_INTERNAL_FUNCTION
		? !(function->common.fn_flags & (ZEND_ACC_CLOSURE | ZEND_ACC_CALL_VIA_TRAMPOLINE))
		: true;
}

/* Create a partial application of 'function'
 * 'declaring_lineno_ptr' should be a pointer the zend_op.lineno or
 * zend_ast.lineno that declares the PFA. The address is used to build a cache
 * key, so it must not be reused while cached. 'declaring_op_array' is retained
 * for that purpose. */
void zend_partial_create(zval *result, zend_class_entry *scope, zval *this_ptr, zend_function *function,
		uint32_t argc, zval *argv, zend_array *extra_named_params,
		const zend_array *named_positions,
		zend_string *declaring_filename,
		const uint32_t *declaring_lineno_ptr,
		const zend_op_array *declaring_op_array, void **cache_slot,
		zend_string *pfa_name, uint32_t flags, uint32_t const_args);

void zend_partial_op_array_dtor(zval *pDest);

END_EXTERN_C()

#endif
