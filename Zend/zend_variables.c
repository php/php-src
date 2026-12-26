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
   | Authors: Andi Gutmans <andi@php.net>                                 |
   |          Zeev Suraski <zeev@php.net>                                 |
   |          Dmitry Stogov <dmitry@php.net>                              |
   +----------------------------------------------------------------------+
*/

#include <stdio.h>
#include "zend.h"
#include "zend_API.h"
#include "zend_ast.h"
#include "zend_globals.h"
#include "zend_constants.h"
#include "zend_list.h"

#ifdef ZEND_CHECK_STACK_LIMIT
/* Called instead of destroying an array or object when the native stack is
 * nearly exhausted. The value is queued; the caller then destroys the queued
 * values in a loop, and values queued while it runs join the same queue, so
 * the rest of the structure is released at a constant stack depth. A queued
 * object holds one reference, like an object whose destructor is running, so
 * it can still be resurrected.
 *
 * Destroying a value may call destructors, which run user code in frames of
 * their own. A value released from such a frame is not left to the loop below
 * but starts a loop of its own, at the stack depth it is at. Otherwise
 * unbounded recursion through destructors would run forever at a constant
 * depth, instead of failing when it reaches the stack limit.
 *
 * The queue is shared by all Fibers, but the loops are not: each one lives on
 * a native stack, and loops of different Fibers can end in any order. The
 * draining state therefore belongs to the native stack, see
 * zend_fiber_switch_context(). A stack that is not draining takes the values
 * left in the queue by loops suspended on other stacks, which then end when
 * they are resumed and find nothing above their base. */
ZEND_COLD void ZEND_FASTCALL zend_defer_garbage(zend_refcounted *p)
{
	if (UNEXPECTED(GC_TYPE(p) == IS_NULL)) {
		/* GC released this object already. */
		return;
	}
	if (GC_TYPE(p) == IS_OBJECT) {
		GC_SET_REFCOUNT(p, 1);
	}
	GC_REMOVE_FROM_BUFFER(p);

	if (EG(deferred_garbage_count) == EG(deferred_garbage_size)) {
		EG(deferred_garbage_size) = EG(deferred_garbage_size) ? EG(deferred_garbage_size) * 2 : 64;
		EG(deferred_garbage) = safe_erealloc(EG(deferred_garbage), EG(deferred_garbage_size), sizeof(zend_refcounted*), 0);
	}
	/* Values queued below this index belong to loops further up the stack. If
	 * there are none, the values left behind by an abandoned loop are released
	 * as well. */
	uint32_t base = EG(deferred_garbage_draining) ? EG(deferred_garbage_count) : 0;
	EG(deferred_garbage)[EG(deferred_garbage_count)++] = p;

	if (EG(deferred_garbage_draining) && EG(deferred_garbage_frame) == EG(current_execute_data)) {
		return;
	}

	bool was_draining = EG(deferred_garbage_draining);
	zend_execute_data *was_frame = EG(deferred_garbage_frame);
	EG(deferred_garbage_draining) = true;
	EG(deferred_garbage_frame) = EG(current_execute_data);
	while (EG(deferred_garbage_count) > base) {
		p = EG(deferred_garbage)[--EG(deferred_garbage_count)];
		if (GC_TYPE(p) == IS_ARRAY) {
			zend_array_destroy_now((zend_array*) p);
		} else if (GC_DELREF(p) == 0) {
			zend_objects_store_del_now((zend_object*) p);
		} else {
			gc_check_possible_root(p);
		}
	}
	EG(deferred_garbage_draining) = was_draining;
	EG(deferred_garbage_frame) = was_frame;

	if (!was_draining) {
		efree(EG(deferred_garbage));
		EG(deferred_garbage) = NULL;
		EG(deferred_garbage_size) = 0;
	}
}
#endif

#if ZEND_DEBUG
static void ZEND_FASTCALL zend_string_destroy(zend_string *str);
#else
# define zend_string_destroy _efree
#endif
static void ZEND_FASTCALL zend_reference_destroy(zend_reference *ref);
static void ZEND_FASTCALL zend_empty_destroy(zend_reference *ref);

typedef void (ZEND_FASTCALL *zend_rc_dtor_func_t)(zend_refcounted *p);

static const zend_rc_dtor_func_t zend_rc_dtor_func[] = {
	[IS_UNDEF] =        (zend_rc_dtor_func_t)zend_empty_destroy,
	[IS_NULL] =         (zend_rc_dtor_func_t)zend_empty_destroy,
	[IS_FALSE] =        (zend_rc_dtor_func_t)zend_empty_destroy,
	[IS_TRUE] =         (zend_rc_dtor_func_t)zend_empty_destroy,
	[IS_LONG] =         (zend_rc_dtor_func_t)zend_empty_destroy,
	[IS_DOUBLE] =       (zend_rc_dtor_func_t)zend_empty_destroy,
	[IS_STRING] =       (zend_rc_dtor_func_t)zend_string_destroy,
	[IS_ARRAY] =        (zend_rc_dtor_func_t)zend_array_destroy,
	[IS_OBJECT] =       (zend_rc_dtor_func_t)zend_objects_store_del,
	[IS_RESOURCE] =     (zend_rc_dtor_func_t)zend_list_free,
	[IS_REFERENCE] =    (zend_rc_dtor_func_t)zend_reference_destroy,
	[IS_CONSTANT_AST] = (zend_rc_dtor_func_t)zend_ast_ref_destroy
};

ZEND_API void ZEND_FASTCALL rc_dtor_func(zend_refcounted *p)
{
	ZEND_ASSERT(GC_TYPE(p) <= IS_CONSTANT_AST);
	zend_rc_dtor_func[GC_TYPE(p)](p);
}

#if ZEND_DEBUG
static void ZEND_FASTCALL zend_string_destroy(zend_string *str)
{
	CHECK_ZVAL_STRING(str);
	ZEND_ASSERT(!ZSTR_IS_INTERNED(str));
	ZEND_ASSERT(GC_REFCOUNT(str) == 0);
	ZEND_ASSERT(!(GC_FLAGS(str) & IS_STR_PERSISTENT));
	efree(str);
}
#endif

static void ZEND_FASTCALL zend_reference_destroy(zend_reference *ref)
{
	ZEND_ASSERT(!ZEND_REF_HAS_TYPE_SOURCES(ref));
	i_zval_ptr_dtor(&ref->val);
	efree_size(ref, sizeof(zend_reference));
}

static void ZEND_FASTCALL zend_empty_destroy(zend_reference *ref)
{
}

ZEND_API void zval_ptr_dtor(zval *zval_ptr) /* {{{ */
{
	i_zval_ptr_dtor(zval_ptr);
}
/* }}} */

ZEND_API void zval_ptr_safe_dtor(zval *zval_ptr)
{
	if (Z_REFCOUNTED_P(zval_ptr)) {
		zend_refcounted *ref = Z_COUNTED_P(zval_ptr);

		if (GC_DELREF(ref) == 0) {
			ZVAL_NULL(zval_ptr);
			rc_dtor_func(ref);
		} else {
			gc_check_possible_root(ref);
		}
	}
}

ZEND_API void zval_internal_ptr_dtor(zval *zval_ptr) /* {{{ */
{
	if (Z_REFCOUNTED_P(zval_ptr)) {
		ZEND_ASSERT(Z_TYPE_P(zval_ptr) == IS_STRING && "Internal zval's can't be arrays, objects, resources or reference");
		zend_refcounted *ref = Z_COUNTED_P(zval_ptr);

		if (GC_DELREF(ref) == 0) {
			zend_string *str = (zend_string*)ref;

			CHECK_ZVAL_STRING(str);
			ZEND_ASSERT(!ZSTR_IS_INTERNED(str));
			ZEND_ASSERT((GC_FLAGS(str) & IS_STR_PERSISTENT));
			free(str);
		}
	}
}
/* }}} */

/* This function should only be used as a copy constructor, i.e. it
 * should only be called AFTER a zval has been copied to another
 * location using ZVAL_COPY_VALUE. Do not call it before copying,
 * otherwise a reference may be leaked. */
ZEND_API void zval_add_ref(zval *p)
{
	if (Z_REFCOUNTED_P(p)) {
		if (Z_ISREF_P(p) && Z_REFCOUNT_P(p) == 1) {
			ZVAL_COPY(p, Z_REFVAL_P(p));
		} else {
			Z_ADDREF_P(p);
		}
	}
}

ZEND_API void ZEND_FASTCALL zval_copy_ctor_func(zval *zvalue)
{
	if (EXPECTED(Z_TYPE_P(zvalue) == IS_ARRAY)) {
		ZVAL_ARR(zvalue, zend_array_dup(Z_ARRVAL_P(zvalue)));
	} else if (EXPECTED(Z_TYPE_P(zvalue) == IS_STRING)) {
		ZEND_ASSERT(!ZSTR_IS_INTERNED(Z_STR_P(zvalue)));
		CHECK_ZVAL_STRING(Z_STR_P(zvalue));
		ZVAL_NEW_STR(zvalue, zend_string_dup(Z_STR_P(zvalue), 0));
	} else {
		ZEND_UNREACHABLE();
	}
}
