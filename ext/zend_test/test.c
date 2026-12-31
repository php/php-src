/*
  +----------------------------------------------------------------------+
  | Copyright © The PHP Group and Contributors.                          |
  +----------------------------------------------------------------------+
  | This source file is subject to the Modified BSD License that is      |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at <https://www.php.net/license/>.        |
  |                                                                      |
  | SPDX-License-Identifier: BSD-3-Clause                                |
  +----------------------------------------------------------------------+
*/

#include "ext/opcache/zend_accelerator_api.h"
#include "zend_API.h"
#include "zend_modules.h"
#include "zend_types.h"
#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "php_ini.h"
#include "ext/standard/info.h"
#include "ext/standard/php_var.h"
#include "php_test.h"
#include "observer.h"
#include "fiber.h"
#include "iterators.h"
#include "object_handlers.h"
#include "zend_attributes.h"
#include "zend_enum.h"
#include "zend_interfaces.h"
#include "zend_weakrefs.h"
#include "Zend/Optimizer/zend_optimizer.h"
#include "Zend/zend_alloc.h"
#include "SAPI.h"
#include "rfc1867.h"
#include "test_arginfo.h"
#include "tmp_methods_arginfo.h"
#include "zend_call_stack.h"
#include "zend_exceptions.h"
#include "zend_generators.h"
#include "zend_system_id.h"
#include "zend_mm_custom_handlers.h"
#include "ext/uri/php_uri.h"
#include "zend_observer.h"
#include "test_decl.h"

#include <signal.h>

#if defined(HAVE_LIBXML) && !defined(PHP_WIN32)
# include <libxml/globals.h>
# include <libxml/parser.h>
#endif

ZEND_DECLARE_MODULE_GLOBALS(zend_test)

static zend_class_entry *zend_test_interface;
static zend_class_entry *zend_test_class;
static zend_class_entry *zend_test_child_class;
static zend_class_entry *zend_test_gen_stub_flag_compatibility_test;
static zend_class_entry *zend_attribute_test_class;
static zend_class_entry *zend_test_trait;
static zend_class_entry *zend_test_trait_for_internal_class;
static zend_class_entry *zend_test_trait_for_internal_class2;
static zend_class_entry *zend_test_class_with_traits;
static zend_class_entry *zend_test_attribute;
static zend_class_entry *zend_test_repeatable_attribute;
static zend_class_entry *zend_test_parameter_attribute;
static zend_class_entry *zend_test_property_attribute;
static zend_class_entry *zend_test_attribute_with_arguments;
static zend_class_entry *zend_test_class_with_method_with_parameter_attribute;
static zend_class_entry *zend_test_child_class_with_method_with_parameter_attribute;
static zend_class_entry *zend_test_class_with_property_attribute;
static zend_class_entry *zend_test_forbid_dynamic_call;
static zend_class_entry *zend_test_ns_foo_class;
static zend_class_entry *zend_test_ns_unlikely_compile_error_class;
static zend_class_entry *zend_test_ns_not_unlikely_compile_error_class;
static zend_class_entry *zend_test_ns_bar_class;
static zend_class_entry *zend_test_ns2_foo_class;
static zend_class_entry *zend_test_ns2_ns_foo_class;
static zend_class_entry *zend_test_unit_enum;
static zend_class_entry *zend_test_string_enum;
static zend_class_entry *zend_test_int_enum;
static zend_class_entry *zend_test_enum_with_interface;
static zend_class_entry *zend_test_magic_call;
static zend_object_handlers zend_test_class_handlers;

static int le_throwing_resource;

static ZEND_FUNCTION(zend_test_func)
{
	RETVAL_STR_COPY(EX(func)->common.function_name);

	/* Cleanup trampoline */
	ZEND_ASSERT(EX(func)->common.fn_flags & ZEND_ACC_CALL_VIA_TRAMPOLINE);
	zend_string_release(EX(func)->common.function_name);
	zend_free_trampoline(EX(func));
	EX(func) = NULL;
}

static ZEND_FUNCTION(zend_trigger_bailout)
{
	ZEND_PARSE_PARAMETERS_NONE();

	zend_error(E_ERROR, "Bailout");
}

static ZEND_FUNCTION(zend_return_non_interned_string)
{
	zend_string *str;
	if (zend_parse_parameters(ZEND_NUM_ARGS(), "S", &str) == FAILURE) {
		RETURN_THROWS();
	}

	RETURN_STRINGL(ZSTR_VAL(str), ZSTR_LEN(str));
}

static ZEND_FUNCTION(zend_test_array_return)
{
	ZEND_PARSE_PARAMETERS_NONE();
}

static ZEND_FUNCTION(zend_test_nullable_array_return)
{
	ZEND_PARSE_PARAMETERS_NONE();

	RETURN_NULL();
}

static ZEND_FUNCTION(zend_test_void_return)
{
	/* dummy */
	ZEND_PARSE_PARAMETERS_NONE();
}

static void pass1(zend_script *script, void *context)
{
	php_printf("pass1\n");
}

static void pass2(zend_script *script, void *context)
{
	php_printf("pass2\n");
}

static ZEND_FUNCTION(zend_test_forward_reference)
{
	zval *value;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_ZVAL(value)
	ZEND_PARSE_PARAMETERS_END();

	ZVAL_COPY(return_value, value);
	zend_return_unwrap_ref(execute_data, return_value);
}

static ZEND_FUNCTION(zend_test_deprecated)
{
	zval *arg1;

	zend_parse_parameters(ZEND_NUM_ARGS(), "|z", &arg1);
}

static ZEND_FUNCTION(zend_test_deprecated_attr)
{
	ZEND_PARSE_PARAMETERS_NONE();
}

static ZEND_FUNCTION(zend_test_nodiscard)
{
	ZEND_PARSE_PARAMETERS_NONE();

	RETURN_LONG(1);
}

static ZEND_FUNCTION(zend_test_deprecated_nodiscard)
{
	ZEND_PARSE_PARAMETERS_NONE();

	RETURN_LONG(1);
}

/* Create a string without terminating null byte. Must be terminated with
 * zend_terminate_string() before destruction, otherwise a warning is issued
 * in debug builds. */
static ZEND_FUNCTION(zend_create_unterminated_string)
{
	zend_string *str, *res;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "S", &str) == FAILURE) {
		RETURN_THROWS();
	}

	res = zend_string_alloc(ZSTR_LEN(str), 0);
	memcpy(ZSTR_VAL(res), ZSTR_VAL(str), ZSTR_LEN(str));
	/* No trailing null byte */

	RETURN_STR(res);
}

/* Enforce terminate null byte on string. This avoids a warning in debug builds. */
static ZEND_FUNCTION(zend_terminate_string)
{
	zend_string *str;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "S", &str) == FAILURE) {
		RETURN_THROWS();
	}

	ZSTR_VAL(str)[ZSTR_LEN(str)] = '\0';
}

/* Cause an intentional memory leak, for testing/debugging purposes */
static ZEND_FUNCTION(zend_leak_bytes)
{
	zend_long leakbytes = 3;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "|l", &leakbytes) == FAILURE) {
		RETURN_THROWS();
	}

	emalloc(leakbytes);
}

static ZEND_FUNCTION(zend_test_serialization_bailout)
{
	bool unserialize, locked;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_BOOL(unserialize)
		Z_PARAM_BOOL(locked)
	ZEND_PARSE_PARAMETERS_END();

	if (unserialize) {
		(void) php_var_unserialize_init();
	} else {
		(void) php_var_serialize_init();
	}
	if (locked) {
		BG(serialize_lock)++;
	}
	zend_bailout();
}

static ZEND_FUNCTION(zend_test_serialization_state)
{
	ZEND_PARSE_PARAMETERS_NONE();

	array_init(return_value);
	add_assoc_long(return_value, "lock", BG(serialize_lock));
	add_assoc_long(return_value, "serialize_level", BG(serialize).level);
	add_assoc_bool(return_value, "serialize_data", BG(serialize).data != NULL);
	add_assoc_long(return_value, "unserialize_level", BG(unserialize).level);
	add_assoc_bool(return_value, "unserialize_data", BG(unserialize).data != NULL);
}

/* Reallocate a block of old_size bytes to new_size bytes and return its block
 * size, along with the block size of a fresh allocation of new_size bytes. */
static ZEND_FUNCTION(zend_test_erealloc_block_size)
{
	zend_long old_size, new_size;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(old_size)
		Z_PARAM_LONG(new_size)
	ZEND_PARSE_PARAMETERS_END();

	if (old_size < 1) {
		zend_argument_value_error(1, "must be greater than 0");
		RETURN_THROWS();
	}
	if (new_size < 1) {
		zend_argument_value_error(2, "must be greater than 0");
		RETURN_THROWS();
	}

	void *ptr = erealloc(emalloc(old_size), new_size);
	void *fresh = emalloc(new_size);

	array_init(return_value);
	add_next_index_long(return_value, zend_mem_block_size(ptr));
	add_next_index_long(return_value, zend_mem_block_size(fresh));

	efree(fresh);
	efree(ptr);
}

static ZEND_FUNCTION(zend_test_emalloc)
{
	zend_long size;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(size)
	ZEND_PARSE_PARAMETERS_END();

	void *ptr = emalloc((size_t)size);

	ZEND_ASSERT(ptr);
	memset(ptr, 0, (size_t)size);

	efree(ptr);
}

static ZEND_FUNCTION(zend_test_callback)
{
	zend_fcall_info fci = empty_fcall_info;
	zend_fcall_info_cache fci_cache = empty_fcall_info_cache;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_FUNC(fci, fci_cache)
	ZEND_PARSE_PARAMETERS_END();

	void *p = malloc(1024);

	zval result;
	fci.retval = &result;
	fci.param_count = 0;
	fci.params = NULL;
	zend_call_function(&fci, &fci_cache);
	zval_ptr_dtor(&result);

	/* Reachable via unwind exit. */
	free(p);
}

/* Leak a refcounted variable */
static ZEND_FUNCTION(zend_leak_variable)
{
	zval *zv;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "z", &zv) == FAILURE) {
		RETURN_THROWS();
	}

	if (!Z_REFCOUNTED_P(zv)) {
		zend_error(E_WARNING, "Cannot leak variable that is not refcounted");
		return;
	}

	Z_ADDREF_P(zv);
}

static ZEND_FUNCTION(zend_delref)
{
	zval *zv;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "z", &zv) == FAILURE) {
		RETURN_THROWS();
	}

	Z_TRY_DELREF_P(zv);

	RETURN_NULL();
}

/* BEGIN ZPP test functions */
static ZEND_FUNCTION(zend_bool)
{
	bool v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_BOOL(v)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_BOOL(v);
}

static ZEND_FUNCTION(zend_bool_or_null)
{
	bool v;
	bool is_null;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_BOOL_OR_NULL(v, is_null)
	ZEND_PARSE_PARAMETERS_END();

	if (is_null) {
		RETURN_NULL();
	}
	RETURN_BOOL(v);
}

static ZEND_FUNCTION(zend_bool_slow_zpp)
{
	bool v;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "b", &v) == FAILURE) {
		RETURN_THROWS();
	}

	RETURN_BOOL(v);
}

static ZEND_FUNCTION(zend_bool_or_null_slow_zpp)
{
	bool v;
	bool is_null;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "b!", &v, &is_null) == FAILURE) {
		RETURN_THROWS();
	}

	if (is_null) {
		RETURN_NULL();
	}
	RETURN_BOOL(v);
}

static ZEND_FUNCTION(zend_int)
{
	zend_long v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(v)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_LONG(v);
}

static ZEND_FUNCTION(zend_int_or_null)
{
	zend_long v;
	bool is_null;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG_OR_NULL(v, is_null)
	ZEND_PARSE_PARAMETERS_END();

	if (is_null) {
		RETURN_NULL();
	}
	RETURN_LONG(v);
}

static ZEND_FUNCTION(zend_int_slow_zpp)
{
	zend_long v;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "l", &v) == FAILURE) {
		RETURN_THROWS();
	}

	RETURN_LONG(v);
}

static ZEND_FUNCTION(zend_int_or_null_slow_zpp)
{
	zend_long v;
	bool is_null;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "l!", &v, &is_null) == FAILURE) {
		RETURN_THROWS();
	}

	if (is_null) {
		RETURN_NULL();
	}
	RETURN_LONG(v);
}

static ZEND_FUNCTION(zend_float)
{
	double v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_DOUBLE(v)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_DOUBLE(v);
}

static ZEND_FUNCTION(zend_float_or_null)
{
	double v;
	bool is_null;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_DOUBLE_OR_NULL(v, is_null)
	ZEND_PARSE_PARAMETERS_END();

	if (is_null) {
		RETURN_NULL();
	}
	RETURN_DOUBLE(v);
}

static ZEND_FUNCTION(zend_float_slow_zpp)
{
	double v;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "d", &v) == FAILURE) {
		RETURN_THROWS();
	}

	RETURN_DOUBLE(v);
}

static ZEND_FUNCTION(zend_float_or_null_slow_zpp)
{
	double v;
	bool is_null;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "d!", &v, &is_null) == FAILURE) {
		RETURN_THROWS();
	}

	if (is_null) {
		RETURN_NULL();
	}
	RETURN_DOUBLE(v);
}

static ZEND_FUNCTION(zend_number)
{
	zval *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_NUMBER(v)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_number_or_null)
{
	zval *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_NUMBER_OR_NULL(v)
	ZEND_PARSE_PARAMETERS_END();

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_number_slow_zpp)
{
	zval *v;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "n", &v) == FAILURE) {
		RETURN_THROWS();
	}

	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_number_or_null_slow_zpp)
{
	zval *v;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "n!", &v) == FAILURE) {
		RETURN_THROWS();
	}

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_object)
{
	zval *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJECT(v)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_object_or_null)
{
	zval *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJECT_OR_NULL(v)
	ZEND_PARSE_PARAMETERS_END();

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_object_slow_zpp)
{
	zval *v;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "o", &v) == FAILURE) {
		RETURN_THROWS();
	}

	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_object_or_null_slow_zpp)
{
	zval *v;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "o!", &v) == FAILURE) {
		RETURN_THROWS();
	}

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_obj)
{
	zend_object *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ(v)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_OBJ_COPY(v);
}

static ZEND_FUNCTION(zend_obj_or_null)
{
	zend_object *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ_OR_NULL(v)
	ZEND_PARSE_PARAMETERS_END();

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_OBJ_COPY(v);
}

static ZEND_FUNCTION(zend_obj_or_class_name)
{
	zend_class_entry *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ_OR_CLASS_NAME(v)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_STR_COPY(v->name);
}

static ZEND_FUNCTION(zend_obj_or_class_name_or_null)
{
	zend_class_entry *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ_OR_CLASS_NAME_OR_NULL(v)
	ZEND_PARSE_PARAMETERS_END();

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_STR_COPY(v->name);
}

static ZEND_FUNCTION(zend_class_name)
{
	zend_class_entry *v = NULL;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_CLASS(v)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_STR_COPY(v->name);
}

static ZEND_FUNCTION(zend_class_name_or_null)
{
	zend_class_entry *v = NULL;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_CLASS_OR_NULL(v)
	ZEND_PARSE_PARAMETERS_END();

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_STR_COPY(v->name);
}

static ZEND_FUNCTION(zend_class_name_slow_zpp)
{
	zend_class_entry *v = NULL;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "C", &v) == FAILURE) {
		RETURN_THROWS();
	}

	RETURN_STR_COPY(v->name);
}

static ZEND_FUNCTION(zend_class_name_or_null_slow_zpp)
{
	zend_class_entry *v = NULL;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "C!", &v) == FAILURE) {
		RETURN_THROWS();
	}

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_STR_COPY(v->name);
}

static ZEND_FUNCTION(zend_object_sdtClass)
{
	zval *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJECT_OF_CLASS(v, zend_standard_class_def)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_object_sdtClass_or_null)
{
	zval *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJECT_OF_CLASS_OR_NULL(v, zend_standard_class_def)
	ZEND_PARSE_PARAMETERS_END();

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_object_sdtClass_slow_zpp)
{
	zval *v;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "O", &v, zend_standard_class_def) == FAILURE) {
		RETURN_THROWS();
	}

	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_object_sdtClass_or_null_slow_zpp)
{
	zval *v;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "O!", &v, zend_standard_class_def) == FAILURE) {
		RETURN_THROWS();
	}

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_obj_sdtClass)
{
	zend_object *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ_OF_CLASS(v, zend_standard_class_def)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_OBJ_COPY(v);
}

static ZEND_FUNCTION(zend_obj_sdtClass_or_null)
{
	zend_object *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ_OF_CLASS_OR_NULL(v, zend_standard_class_def)
	ZEND_PARSE_PARAMETERS_END();

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_OBJ_COPY(v);
}

static ZEND_FUNCTION(zend_obj_stdclass_or_string)
{
	zend_string *str;
	zend_object *object;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ_OF_CLASS_OR_STR(object, zend_standard_class_def, str)
	ZEND_PARSE_PARAMETERS_END();

	if (str) {
		RETURN_STR_COPY(str);
	} else {
		RETURN_OBJ_COPY(object);
	}
}

static ZEND_FUNCTION(zend_obj_stdclass_or_string_or_null)
{
	zend_string *str;
	zend_object *object;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ_OF_CLASS_OR_STR_OR_NULL(object, zend_standard_class_def, str)
	ZEND_PARSE_PARAMETERS_END();

	if (str) {
		RETURN_STR_COPY(str);
	} else if (object) {
		RETURN_OBJ_COPY(object);
	} else {
		RETURN_NULL();
	}
}

static ZEND_FUNCTION(zend_obj_stdclass_or_int)
{
	zend_long l;
	zend_object *object;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ_OF_CLASS_OR_LONG(object, zend_standard_class_def, l)
	ZEND_PARSE_PARAMETERS_END();

	if (object) {
		RETURN_OBJ_COPY(object);
	} else {
		RETURN_LONG(l);
	}
}

static ZEND_FUNCTION(zend_obj_stdclass_or_int_or_null)
{
	zend_long l;
	zend_object *object;
	bool is_null;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ_OF_CLASS_OR_LONG_OR_NULL(object, zend_standard_class_def, l, is_null)
	ZEND_PARSE_PARAMETERS_END();

	if (is_null) {
		RETURN_NULL();
	} else if (object) {
		RETURN_OBJ_COPY(object);
	} else {
		RETURN_LONG(l);
	}
}

static ZEND_FUNCTION(zend_resource)
{
	zval *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_RESOURCE(v)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_resource_or_null)
{
	zval *v;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_RESOURCE_OR_NULL(v)
	ZEND_PARSE_PARAMETERS_END();

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_resource_slow_zpp)
{
	zval *v;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "r", &v) == FAILURE) {
		RETURN_THROWS();
	}

	RETURN_COPY(v);
}

static ZEND_FUNCTION(zend_resource_or_null_slow_zpp)
{
	zval *v;

	if (zend_parse_parameters(ZEND_NUM_ARGS(), "r!", &v) == FAILURE) {
		RETURN_THROWS();
	}

	if (v == NULL) {
		RETURN_NULL();
	}
	RETURN_COPY(v);
}

/* Tests Z_PARAM_OBJ_OR_STR */
static ZEND_FUNCTION(zend_string_or_object)
{
	zend_string *str;
	zend_object *object;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ_OR_STR(object, str)
	ZEND_PARSE_PARAMETERS_END();

	if (str) {
		RETURN_STR_COPY(str);
	} else {
		RETURN_OBJ_COPY(object);
	}
}

/* Tests Z_PARAM_OBJ_OR_STR_OR_NULL */
static ZEND_FUNCTION(zend_string_or_object_or_null)
{
	zend_string *str;
	zend_object *object;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ_OR_STR_OR_NULL(object, str)
	ZEND_PARSE_PARAMETERS_END();

	if (str) {
		RETURN_STR_COPY(str);
	} else if (object) {
		RETURN_OBJ_COPY(object);
	} else {
		RETURN_NULL();
	}
}

/* Tests Z_PARAM_NUMBER_OR_STR */
static ZEND_FUNCTION(zend_number_or_string)
{
	zval *input;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_NUMBER_OR_STR(input)
	ZEND_PARSE_PARAMETERS_END();

	switch (Z_TYPE_P(input)) {
		case IS_LONG:
			RETURN_LONG(Z_LVAL_P(input));
		case IS_DOUBLE:
			RETURN_DOUBLE(Z_DVAL_P(input));
		case IS_STRING:
			RETURN_STR_COPY(Z_STR_P(input));
		default: ZEND_UNREACHABLE();
	}
}

/* Tests Z_PARAM_NUMBER_OR_STR_OR_NULL */
static ZEND_FUNCTION(zend_number_or_string_or_null)
{
	zval *input;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_NUMBER_OR_STR_OR_NULL(input)
	ZEND_PARSE_PARAMETERS_END();

	if (!input) {
		RETURN_NULL();
	}

	switch (Z_TYPE_P(input)) {
		case IS_LONG:
			RETURN_LONG(Z_LVAL_P(input));
		case IS_DOUBLE:
			RETURN_DOUBLE(Z_DVAL_P(input));
		case IS_STRING:
			RETURN_STR_COPY(Z_STR_P(input));
		default: ZEND_UNREACHABLE();
	}
}

/* TESTS Z_PARAM_ITERABLE and Z_PARAM_ITERABLE_OR_NULL */
static ZEND_FUNCTION(zend_iterable)
{
	zval *arg1, *arg2;

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_ITERABLE(arg1)
		Z_PARAM_OPTIONAL
		Z_PARAM_ITERABLE_OR_NULL(arg2)
	ZEND_PARSE_PARAMETERS_END();
}

static ZEND_FUNCTION(zend_iterable_legacy)
{
	zval *arg1, *arg2;

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_ITERABLE(arg1)
		Z_PARAM_OPTIONAL
		Z_PARAM_ITERABLE_OR_NULL(arg2)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_COPY(arg1);
}

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_zend_iterable_legacy, 0, 1, IS_ITERABLE, 0)
	ZEND_ARG_TYPE_INFO(0, arg1, IS_ITERABLE, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, arg2, IS_ITERABLE, 1, "null")
ZEND_END_ARG_INFO()

static const zend_function_entry ext_function_legacy[] = {
	ZEND_FE(zend_iterable_legacy, arginfo_zend_iterable_legacy)
	ZEND_FE_END
};
/* END ZPP test functions */

static ZEND_FUNCTION(zend_test_compile_string)
{
	zend_string *source_string = NULL;
	zend_string *filename = NULL;
	zend_long position = ZEND_COMPILE_POSITION_AT_OPEN_TAG;

	ZEND_PARSE_PARAMETERS_START(3, 3)
		Z_PARAM_STR(source_string)
		Z_PARAM_PATH_STR(filename)
		Z_PARAM_LONG(position)
	ZEND_PARSE_PARAMETERS_END();

	zend_op_array *op_array = NULL;

	op_array = compile_string(source_string, ZSTR_VAL(filename), position);

	if (op_array) {
		zval retval;

		zend_try {
			ZVAL_UNDEF(&retval);
			zend_execute(op_array, &retval);
		} zend_catch {
			destroy_op_array(op_array);
			efree_size(op_array, sizeof(zend_op_array));
			zend_bailout();
		} zend_end_try();

		destroy_op_array(op_array);
		efree_size(op_array, sizeof(zend_op_array));
	}

	return;
}

static ZEND_FUNCTION(zend_weakmap_attach)
{
	zval *value;
	zend_object *obj;

	ZEND_PARSE_PARAMETERS_START(2, 2)
			Z_PARAM_OBJ(obj)
			Z_PARAM_ZVAL(value)
	ZEND_PARSE_PARAMETERS_END();

	if (zend_weakrefs_hash_add(ZT_G(global_weakmap), obj, value)) {
		Z_TRY_ADDREF_P(value);
		RETURN_TRUE;
	}
	RETURN_FALSE;
}

static ZEND_FUNCTION(zend_weakmap_remove)
{
	zend_object *obj;

	ZEND_PARSE_PARAMETERS_START(1, 1)
			Z_PARAM_OBJ(obj)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_BOOL(zend_weakrefs_hash_del(ZT_G(global_weakmap), obj) == SUCCESS);
}

static ZEND_FUNCTION(zend_weakmap_dump)
{
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_ARR(zend_array_dup(ZT_G(global_weakmap)));
}

static ZEND_FUNCTION(zend_get_current_func_name)
{
    ZEND_PARSE_PARAMETERS_NONE();

    zend_string *function_name = get_function_or_method_name(EG(current_execute_data)->prev_execute_data->func);

    RETURN_STR(function_name);
}

#if defined(HAVE_LIBXML) && !defined(PHP_WIN32)
static ZEND_FUNCTION(zend_test_override_libxml_global_state)
{
	ZEND_PARSE_PARAMETERS_NONE();

	ZEND_DIAGNOSTIC_IGNORED_START("-Wdeprecated-declarations")
	xmlLoadExtDtdDefaultValue = 1;
	xmlDoValidityCheckingDefaultValue = 1;
	(void) xmlPedanticParserDefault(1);
	(void) xmlSubstituteEntitiesDefault(1);
	(void) xmlLineNumbersDefault(1);
	(void) xmlKeepBlanksDefault(0);
	ZEND_DIAGNOSTIC_IGNORED_END
}
#endif

/* Call a method on a class or object using zend_call_method() */
static ZEND_FUNCTION(zend_call_method)
{
	zend_string *method_name;
	zval *class_or_object, *arg1 = NULL, *arg2 = NULL;
	zend_object *obj = NULL;
	zend_class_entry *ce = NULL;
	int argc = ZEND_NUM_ARGS();

	ZEND_PARSE_PARAMETERS_START(2, 4)
		Z_PARAM_ZVAL(class_or_object)
		Z_PARAM_STR(method_name)
		Z_PARAM_OPTIONAL
		Z_PARAM_ZVAL(arg1)
		Z_PARAM_ZVAL(arg2)
	ZEND_PARSE_PARAMETERS_END();

	if (Z_TYPE_P(class_or_object) == IS_OBJECT) {
		obj = Z_OBJ_P(class_or_object);
		ce = obj->ce;
	} else if (Z_TYPE_P(class_or_object) == IS_STRING) {
		ce = zend_lookup_class(Z_STR_P(class_or_object));
		if (!ce) {
			zend_error_noreturn(E_ERROR, "Unknown class '%pS'", Z_STR_P(class_or_object));
		}
	} else {
		zend_argument_type_error(1, "must be of type object|string, %s given", zend_zval_value_name(class_or_object));
		return;
	}

	ZEND_ASSERT((argc >= 2) && (argc <= 4));
	zend_call_method(obj, ce, NULL, ZSTR_VAL(method_name), ZSTR_LEN(method_name), return_value, argc - 2, arg1, arg2);
}

/* Instantiate a class and run the constructor via object_init_with_constructor */
static ZEND_FUNCTION(zend_object_init_with_constructor)
{
	zend_class_entry *ce = NULL;
	zval *args;
	uint32_t num_args;
	HashTable *named_args;

	ZEND_PARSE_PARAMETERS_START(1, -1)
		Z_PARAM_CLASS(ce)
		Z_PARAM_VARIADIC_WITH_NAMED(args, num_args, named_args)
	ZEND_PARSE_PARAMETERS_END();

	zval obj;
	/* We don't use return_value directly to check for memory leaks of the API on failure */
	zend_result status = object_init_with_constructor(&obj, ce, num_args, args, named_args);
	if (status == FAILURE) {
		RETURN_THROWS();
	}
	ZEND_ASSERT(!EG(exception));
	ZVAL_COPY_VALUE(return_value, &obj);
}

/* Instantiate a class and run the constructor via object_init_with_constructor */
static ZEND_FUNCTION(zend_object_init_with_constructor_array)
{
	zend_class_entry *ce = NULL;
	HashTable *args;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_CLASS(ce)
		Z_PARAM_ARRAY_HT(args)
	ZEND_PARSE_PARAMETERS_END();

	zval obj;
	/* We don't use return_value directly to check for memory leaks of the API on failure */
	zend_result status = object_init_with_constructor(&obj, ce, 0, NULL, args);
	if (status == FAILURE) {
		RETURN_THROWS();
	}
	ZEND_ASSERT(!EG(exception));
	ZVAL_COPY_VALUE(return_value, &obj);
}

static ZEND_FUNCTION(zend_call_method_if_exists)
{
	zend_object *obj = NULL;
	zend_string *method_name;
	uint32_t num_args = 0;
	zval *args = NULL;
	ZEND_PARSE_PARAMETERS_START(2, -1)
		Z_PARAM_OBJ(obj)
		Z_PARAM_STR(method_name)
		Z_PARAM_VARIADIC('*', args, num_args)
	ZEND_PARSE_PARAMETERS_END();

	zend_result status = zend_call_method_if_exists(obj, method_name, return_value, num_args, args);
	if (status == FAILURE) {
		ZEND_ASSERT(Z_ISUNDEF_P(return_value));
		if (EG(exception)) {
			RETURN_THROWS();
		}
		RETURN_NULL();
	}
	if (Z_TYPE_P(return_value) == IS_REFERENCE) {
		zend_unwrap_reference(return_value);
	}
}

static ZEND_FUNCTION(zend_test_call_with_consumed_args)
{
	zend_fcall_info fci = empty_fcall_info;
	zend_fcall_info_cache fcc = empty_fcall_info_cache;
	zval *args;
	zend_long consumed_args;
	zval retval;
	uint32_t actual_consumed_args = 0;
	uint32_t i;
	zend_result call_result;

	ZEND_PARSE_PARAMETERS_START(3, 3)
		Z_PARAM_FUNC(fci, fcc)
		Z_PARAM_ARRAY(args)
		Z_PARAM_LONG(consumed_args)
	ZEND_PARSE_PARAMETERS_END();

	if (!ZEND_IN_RANGE_OF(consumed_args, uint32_t)) {
		zend_argument_value_error(3, "must be between 0 and %u", UINT32_MAX);
		RETURN_THROWS();
	}

	zend_fcall_info_args(&fci, args);

	ZVAL_UNDEF(&retval);
	fci.retval = &retval;
	fci.consumed_args = (uint32_t) consumed_args;

	call_result = zend_call_function(&fci, &fcc);

	for (i = 0; i < fci.param_count && i < 32; i++) {
		if (Z_ISUNDEF(fci.params[i])) {
			actual_consumed_args |= (1u << i);
		}
	}

	zend_fcall_info_args_clear(&fci, true);

	if (call_result == FAILURE || EG(exception)) {
		if (!Z_ISUNDEF(retval)) {
			zval_ptr_dtor(&retval);
		}
		RETURN_THROWS();
	}

	array_init(return_value);
	add_assoc_long(return_value, "consumed_args", actual_consumed_args);

	if (Z_ISUNDEF(retval)) {
		add_assoc_null(return_value, "retval");
	} else {
		add_assoc_zval(return_value, "retval", &retval);
	}
}

static ZEND_FUNCTION(zend_test_refcount)
{
	zval *value;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_ZVAL(value)
	ZEND_PARSE_PARAMETERS_END();

	if (!Z_REFCOUNTED_P(value)) {
		RETURN_LONG(-1);
	}

	RETURN_LONG(Z_REFCOUNT_P(value));
}

static ZEND_FUNCTION(zend_get_unit_enum)
{
	ZEND_PARSE_PARAMETERS_NONE();

	RETURN_OBJ_COPY(zend_enum_get_case_by_id(zend_test_unit_enum, ZEND_ENUM_ZendTestUnitEnum_Foo));
}

static ZEND_FUNCTION(zend_test_zend_ini_parse_quantity)
{
	zend_string *str;
	zend_string *errstr;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(str)
	ZEND_PARSE_PARAMETERS_END();

	RETVAL_LONG(zend_ini_parse_quantity(str, &errstr));

	if (errstr) {
		zend_error(E_WARNING, "%pS", errstr);
		zend_string_release(errstr);
	}
}

static ZEND_FUNCTION(zend_test_zend_ini_parse_uquantity)
{
	zend_string *str;
	zend_string *errstr;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(str)
	ZEND_PARSE_PARAMETERS_END();

	RETVAL_LONG((zend_long)zend_ini_parse_uquantity(str, &errstr));

	if (errstr) {
		zend_error(E_WARNING, "%pS", errstr);
		zend_string_release(errstr);
	}
}

static ZEND_FUNCTION(zend_test_zend_ini_str)
{
	ZEND_PARSE_PARAMETERS_NONE();

	RETURN_STR(ZT_G(str_test));
}

static ZEND_FUNCTION(zend_test_zstr_init_literal)
{
	ZEND_PARSE_PARAMETERS_NONE();

	RETURN_STR(ZSTR_INIT_LITERAL("foo\0bar", false));
}

static ZEND_FUNCTION(zend_test_is_string_marked_as_valid_utf8)
{
	zend_string *str;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(str)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_BOOL(ZSTR_IS_VALID_UTF8(str));
}

static ZEND_FUNCTION(ZendTestNS2_namespaced_func)
{
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_TRUE;
}

static ZEND_FUNCTION(ZendTestNS2_namespaced_deprecated_func)
{
	ZEND_PARSE_PARAMETERS_NONE();
}

static ZEND_FUNCTION(ZendTestNS2_ZendSubNS_namespaced_func)
{
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_TRUE;
}

static ZEND_FUNCTION(ZendTestNS2_ZendSubNS_namespaced_deprecated_func)
{
	ZEND_PARSE_PARAMETERS_NONE();
}

static ZEND_FUNCTION(zend_test_parameter_with_attribute)
{
	zend_string *parameter;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(parameter)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_LONG(1);
}

static ZEND_FUNCTION(zend_test_attribute_with_named_argument)
{
	ZEND_PARSE_PARAMETERS_NONE();
}

#ifdef ZEND_CHECK_STACK_LIMIT
static ZEND_FUNCTION(zend_test_zend_call_stack_get)
{
	zend_call_stack stack;

	ZEND_PARSE_PARAMETERS_NONE();

	if (zend_call_stack_get(&stack)) {
		zend_string *str;

		array_init(return_value);

		str = strpprintf(0, "%p", stack.base);
		add_assoc_str(return_value, "base", str);

		str = strpprintf(0, "0x%zx", stack.max_size);
		add_assoc_str(return_value, "max_size", str);

		str = strpprintf(0, "%p", zend_call_stack_position());
		add_assoc_str(return_value, "position", str);

		str = strpprintf(0, "%p", EG(stack_limit));
		add_assoc_str(return_value, "EG(stack_limit)", str);

		return;
	}

	RETURN_NULL();
}

zend_long (*volatile zend_call_stack_use_all_fun)(void *limit);

static zend_long zend_call_stack_use_all(void *limit)
{
	if (zend_call_stack_overflowed(limit)) {
		return 1;
	}

	return 1 + zend_call_stack_use_all_fun(limit);
}

static ZEND_FUNCTION(zend_test_zend_call_stack_use_all)
{
	zend_call_stack stack;

	ZEND_PARSE_PARAMETERS_NONE();

	if (!zend_call_stack_get(&stack)) {
		return;
	}

	zend_call_stack_use_all_fun = zend_call_stack_use_all;

	void *limit = zend_call_stack_limit(stack.base, stack.max_size, 4096);

	RETURN_LONG(zend_call_stack_use_all(limit));
}
#endif /* ZEND_CHECK_STACK_LIMIT */

static ZEND_FUNCTION(zend_get_map_ptr_last)
{
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_LONG(CG(map_ptr_last));
}

static ZEND_FUNCTION(zend_test_crash)
{
	zend_string *message = NULL;

	ZEND_PARSE_PARAMETERS_START(0, 1)
		Z_PARAM_OPTIONAL
		Z_PARAM_STR_OR_NULL(message)
	ZEND_PARSE_PARAMETERS_END();

	if (message) {
		php_printf("%pS", message);
	}

	char *invalid = (char *) 1;
	php_printf("%s", invalid);
}

static ZEND_FUNCTION(zend_test_uri_parser)
{
	zend_string *uri_string;
	zend_string *parser_name;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_STR(uri_string)
		Z_PARAM_STR(parser_name)
	ZEND_PARSE_PARAMETERS_END();

	const php_uri_parser *parser = php_uri_get_parser(parser_name);
	if (parser == NULL) {
		zend_argument_value_error(2, "Unknown parser");
		RETURN_THROWS();
	}

	php_uri_internal *uri = php_uri_parse(parser, ZSTR_VAL(uri_string), ZSTR_LEN(uri_string), false);
	if (uri == NULL) {
		RETURN_THROWS();
	}

	php_uri *uri_struct = php_uri_parse_to_struct(parser, ZSTR_VAL(uri_string), ZSTR_LEN(uri_string), PHP_URI_COMPONENT_READ_MODE_RAW, false);
	if (uri_struct == NULL) {
		RETURN_THROWS();
	}

	zval value;

	array_init(return_value);
	zval normalized;
	array_init(&normalized);
	php_uri_get_scheme(uri, PHP_URI_COMPONENT_READ_MODE_NORMALIZED_ASCII, &value);
	zend_hash_add(Z_ARR(normalized), ZSTR_KNOWN(ZEND_STR_SCHEME), &value);
	php_uri_get_username(uri, PHP_URI_COMPONENT_READ_MODE_NORMALIZED_ASCII, &value);
	zend_hash_add(Z_ARR(normalized), ZSTR_KNOWN(ZEND_STR_USERNAME), &value);
	php_uri_get_password(uri, PHP_URI_COMPONENT_READ_MODE_NORMALIZED_ASCII, &value);
	zend_hash_add(Z_ARR(normalized), ZSTR_KNOWN(ZEND_STR_PASSWORD), &value);
	php_uri_get_host(uri, PHP_URI_COMPONENT_READ_MODE_NORMALIZED_ASCII, &value);
	zend_hash_add(Z_ARR(normalized), ZSTR_KNOWN(ZEND_STR_HOST), &value);
	php_uri_get_port(uri, PHP_URI_COMPONENT_READ_MODE_NORMALIZED_ASCII, &value);
	zend_hash_add(Z_ARR(normalized), ZSTR_KNOWN(ZEND_STR_PORT), &value);
	php_uri_get_path(uri, PHP_URI_COMPONENT_READ_MODE_NORMALIZED_ASCII, &value);
	zend_hash_add(Z_ARR(normalized), ZSTR_KNOWN(ZEND_STR_PATH), &value);
	php_uri_get_query(uri, PHP_URI_COMPONENT_READ_MODE_NORMALIZED_ASCII, &value);
	zend_hash_add(Z_ARR(normalized), ZSTR_KNOWN(ZEND_STR_QUERY), &value);
	php_uri_get_fragment(uri, PHP_URI_COMPONENT_READ_MODE_NORMALIZED_ASCII, &value);
	zend_hash_add(Z_ARR(normalized), ZSTR_KNOWN(ZEND_STR_FRAGMENT), &value);
	zend_hash_str_add(Z_ARR_P(return_value), "normalized", strlen("normalized"), &normalized);
	zval raw;
	array_init(&raw);
	php_uri_get_scheme(uri, PHP_URI_COMPONENT_READ_MODE_RAW, &value);
	zend_hash_add(Z_ARR(raw), ZSTR_KNOWN(ZEND_STR_SCHEME), &value);
	php_uri_get_username(uri, PHP_URI_COMPONENT_READ_MODE_RAW, &value);
	zend_hash_add(Z_ARR(raw), ZSTR_KNOWN(ZEND_STR_USERNAME), &value);
	php_uri_get_password(uri, PHP_URI_COMPONENT_READ_MODE_RAW, &value);
	zend_hash_add(Z_ARR(raw), ZSTR_KNOWN(ZEND_STR_PASSWORD), &value);
	php_uri_get_host(uri, PHP_URI_COMPONENT_READ_MODE_RAW, &value);
	zend_hash_add(Z_ARR(raw), ZSTR_KNOWN(ZEND_STR_HOST), &value);
	php_uri_get_port(uri, PHP_URI_COMPONENT_READ_MODE_RAW, &value);
	zend_hash_add(Z_ARR(raw), ZSTR_KNOWN(ZEND_STR_PORT), &value);
	php_uri_get_path(uri, PHP_URI_COMPONENT_READ_MODE_RAW, &value);
	zend_hash_add(Z_ARR(raw), ZSTR_KNOWN(ZEND_STR_PATH), &value);
	php_uri_get_query(uri, PHP_URI_COMPONENT_READ_MODE_RAW, &value);
	zend_hash_add(Z_ARR(raw), ZSTR_KNOWN(ZEND_STR_QUERY), &value);
	php_uri_get_fragment(uri, PHP_URI_COMPONENT_READ_MODE_RAW, &value);
	zend_hash_add(Z_ARR(raw), ZSTR_KNOWN(ZEND_STR_FRAGMENT), &value);
	zend_hash_str_add(Z_ARR_P(return_value), "raw", strlen("raw"), &raw);
	zval from_struct;
	zval dummy;
	array_init(&from_struct);
	if (uri_struct->scheme) {
		ZVAL_STR_COPY(&dummy, uri_struct->scheme);
	} else {
		ZVAL_NULL(&dummy);
	}
	zend_hash_add(Z_ARR(from_struct), ZSTR_KNOWN(ZEND_STR_SCHEME), &dummy);
	if (uri_struct->user) {
		ZVAL_STR_COPY(&dummy, uri_struct->user);
	} else {
		ZVAL_NULL(&dummy);
	}
	zend_hash_add(Z_ARR(from_struct), ZSTR_KNOWN(ZEND_STR_USERNAME), &dummy);
	if (uri_struct->password) {
		ZVAL_STR_COPY(&dummy, uri_struct->password);
	} else {
		ZVAL_NULL(&dummy);
	}
	zend_hash_add(Z_ARR(from_struct), ZSTR_KNOWN(ZEND_STR_PASSWORD), &dummy);
	if (uri_struct->host) {
		ZVAL_STR_COPY(&dummy, uri_struct->host);
	} else {
		ZVAL_NULL(&dummy);
	}
	zend_hash_add(Z_ARR(from_struct), ZSTR_KNOWN(ZEND_STR_HOST), &dummy);
	ZVAL_LONG(&dummy, uri_struct->port);
	zend_hash_add(Z_ARR(from_struct), ZSTR_KNOWN(ZEND_STR_PORT), &dummy);
	if (uri_struct->path) {
		ZVAL_STR_COPY(&dummy, uri_struct->path);
	} else {
		ZVAL_NULL(&dummy);
	}
	zend_hash_add(Z_ARR(from_struct), ZSTR_KNOWN(ZEND_STR_PATH), &dummy);
	if (uri_struct->query) {
		ZVAL_STR_COPY(&dummy, uri_struct->query);
	} else {
		ZVAL_NULL(&dummy);
	}
	zend_hash_add(Z_ARR(from_struct), ZSTR_KNOWN(ZEND_STR_QUERY), &dummy);
	if (uri_struct->fragment) {
		ZVAL_STR_COPY(&dummy, uri_struct->fragment);
	} else {
		ZVAL_NULL(&dummy);
	}
	zend_hash_add(Z_ARR(from_struct), ZSTR_KNOWN(ZEND_STR_FRAGMENT), &dummy);
	zend_hash_str_add(Z_ARR_P(return_value), "struct", strlen("struct"), &from_struct);

	php_uri_struct_free(uri_struct);
	php_uri_free(uri);
}

static ZEND_FUNCTION(zend_test_raise_and_throw)
{
	zend_long signo;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(signo)
	ZEND_PARSE_PARAMETERS_END();

	if (raise((int) signo) != 0) {
		zend_throw_error(NULL, "raise() failed");
		RETURN_THROWS();
	}

	zend_throw_exception(NULL, "Exception after raise()", 0);
}

static bool has_opline(zend_execute_data *execute_data)
{
	return execute_data
		&& execute_data->func
		&& ZEND_USER_CODE(execute_data->func->type)
		&& execute_data->opline
	;
}

void * zend_test_custom_malloc(size_t len ZEND_FILE_LINE_DC ZEND_FILE_LINE_ORIG_DC)
{
	if (has_opline(EG(current_execute_data))) {
		assert(EG(current_execute_data)->opline->lineno != (uint32_t)-1);
	}
	return _zend_mm_alloc(ZT_G(zend_orig_heap), len ZEND_FILE_LINE_EMPTY_CC ZEND_FILE_LINE_EMPTY_CC);
}

void zend_test_custom_free(void *ptr ZEND_FILE_LINE_DC ZEND_FILE_LINE_ORIG_DC)
{
	if (has_opline(EG(current_execute_data))) {
		assert(EG(current_execute_data)->opline->lineno != (uint32_t)-1);
	}
	_zend_mm_free(ZT_G(zend_orig_heap), ptr ZEND_FILE_LINE_EMPTY_CC ZEND_FILE_LINE_EMPTY_CC);
}

void * zend_test_custom_realloc(void * ptr, size_t len ZEND_FILE_LINE_DC ZEND_FILE_LINE_ORIG_DC)
{
	if (has_opline(EG(current_execute_data))) {
		assert(EG(current_execute_data)->opline->lineno != (uint32_t)-1);
	}
	return _zend_mm_realloc(ZT_G(zend_orig_heap), ptr, len ZEND_FILE_LINE_EMPTY_CC ZEND_FILE_LINE_EMPTY_CC);
}

static void zend_test_reset_heap(zend_zend_test_globals *zend_test_globals)
{
	if (zend_test_globals->zend_test_heap) {
		free(zend_test_globals->zend_test_heap);
		zend_test_globals->zend_test_heap = NULL;
		zend_mm_set_heap(zend_test_globals->zend_orig_heap);
	}
}

static PHP_INI_MH(OnUpdateZendTestObserveOplineInZendMM)
{
	if (new_value == NULL) {
		return FAILURE;
	}

	int int_value = zend_ini_parse_bool(new_value);

	if (int_value == 1) {
		// `zend_mm_heap` is a private struct, so we have not way to find the
		// actual size, but 4096 bytes should be enough
		ZT_G(zend_test_heap) = malloc(4096);
		memset(ZT_G(zend_test_heap), 0, 4096);
		zend_mm_set_custom_handlers(
			ZT_G(zend_test_heap),
			zend_test_custom_malloc,
			zend_test_custom_free,
			zend_test_custom_realloc
		);
		ZT_G(zend_orig_heap) = zend_mm_get_heap();
		zend_mm_set_heap(ZT_G(zend_test_heap));
	} else {
		zend_test_reset_heap(ZEND_MODULE_GLOBALS_BULK(zend_test));
	}
	return OnUpdateBool(entry, new_value, mh_arg1, mh_arg2, mh_arg3, stage);
}

static ZEND_FUNCTION(zend_test_child_init_count)
{
	ZEND_PARSE_PARAMETERS_NONE();

	RETURN_LONG(ZT_G(child_init_count));
}

static ZEND_FUNCTION(zend_test_fill_packed_array)
{
	HashTable *parameter;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_ARRAY_HT_EX(parameter, 0, 1)
	ZEND_PARSE_PARAMETERS_END();

	if (!HT_IS_PACKED(parameter)) {
		zend_argument_value_error(1, "must be a packed array");
		RETURN_THROWS();
	}

	zend_hash_extend(parameter, parameter->nNumUsed + 10, true);
	ZEND_HASH_FILL_PACKED(parameter) {
		for (int i = 0; i < 10; i++) {
			zval value;
			ZVAL_LONG(&value, i);
			ZEND_HASH_FILL_ADD(&value);
		}
	} ZEND_HASH_FILL_END();
}

static ZEND_FUNCTION(get_open_basedir)
{
	ZEND_PARSE_PARAMETERS_NONE();
	if (PG(open_basedir)) {
		RETURN_STRING(PG(open_basedir));
	} else {
		RETURN_NULL();
	}
}

static PHP_INI_MH(OnUpdateZendTestWarnOnStartup)
{
	zend_result result = OnUpdateBool(entry, new_value, mh_arg1, mh_arg2, mh_arg3, stage);
	if (result == SUCCESS) {
		if (*(bool *)ZEND_INI_GET_ADDR()) {
			zend_error(E_WARNING, "Test startup warning from zend_test");
		}
	}
	return result;
}

typedef struct zend_test_native_map {
	zval source; /* array or Traversable */
	zend_object_iterator *iter;
	uint32_t pos;
	bool started;
	zend_fcall_info_cache fcc;
} zend_test_native_map;

static bool zend_test_native_map_resume(zend_generator *generator, void *data)
{
	zend_test_native_map *map = data;
	zval args[2], *value;

	if (Z_TYPE(map->source) == IS_ARRAY) {
		HashTable *ht = Z_ARRVAL(map->source);
		do {
			if (map->pos >= ht->nNumUsed) {
				return false;
			}
			if (HT_IS_PACKED(ht)) {
				value = &ht->arPacked[map->pos];
				ZVAL_LONG(&args[1], map->pos);
			} else {
				Bucket *p = &ht->arData[map->pos];
				value = &p->val;
				if (p->key) {
					ZVAL_STR_COPY(&args[1], p->key);
				} else {
					ZVAL_LONG(&args[1], p->h);
				}
			}
			map->pos++;
		} while (Z_ISUNDEF_P(value));
		ZVAL_COPY_DEREF(&args[0], value);
	} else {
		if (!map->started) {
			map->started = true;
			zend_class_entry *ce = Z_OBJCE(map->source);
			map->iter = ce->get_iterator(ce, &map->source, 0);
			if (!map->iter || EG(exception)) {
				if (!EG(exception)) {
					zend_throw_error(NULL, "Object of type %pS did not create an Iterator", ce->name);
				}
				return false;
			}
			if (map->iter->funcs->rewind) {
				map->iter->funcs->rewind(map->iter);
			}
		} else {
			map->iter->index++;
			map->iter->funcs->move_forward(map->iter);
		}
		if (EG(exception) || map->iter->funcs->valid(map->iter) != SUCCESS) {
			return false;
		}
		value = map->iter->funcs->get_current_data(map->iter);
		if (EG(exception) || !value) {
			return false;
		}
		ZVAL_COPY_DEREF(&args[0], value);
		if (map->iter->funcs->get_current_key) {
			map->iter->funcs->get_current_key(map->iter, &args[1]);
			if (EG(exception)) {
				zval_ptr_dtor(&args[0]);
				return false;
			}
		} else {
			ZVAL_LONG(&args[1], map->iter->index);
		}
	}

	zend_call_known_fcc(&map->fcc, &generator->value, 2, args, NULL);
	zval_ptr_dtor(&args[0]);
	if (EG(exception)) {
		zval_ptr_dtor(&args[1]);
		return false;
	}
	ZVAL_COPY_VALUE(&generator->key, &args[1]);
	return true;
}

static void zend_test_native_map_free(void *data)
{
	zend_test_native_map *map = data;
	if (map->iter) {
		zend_iterator_dtor(map->iter);
	}
	zval_ptr_dtor(&map->source);
	zend_fcc_dtor(&map->fcc);
	efree(map);
}

static void zend_test_native_map_get_gc(void *data, zend_get_gc_buffer *gc_buffer)
{
	zend_test_native_map *map = data;
	zend_get_gc_buffer_add_zval(gc_buffer, &map->source);
	if (map->iter) {
		zend_get_gc_buffer_add_obj(gc_buffer, &map->iter->std);
	}
	zend_get_gc_buffer_add_fcc(gc_buffer, &map->fcc);
}

static const zend_native_generator_funcs zend_test_native_map_funcs = {
	zend_test_native_map_resume,
	zend_test_native_map_free,
	zend_test_native_map_get_gc,
	NULL,
};

static void zend_test_native_generator_map_create(INTERNAL_FUNCTION_PARAMETERS)
{
	zval *iterable;
	zend_fcall_info fci;
	zend_fcall_info_cache fcc;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_ITERABLE(iterable)
		Z_PARAM_FUNC(fci, fcc)
	ZEND_PARSE_PARAMETERS_END();

	zend_test_native_map *map = ecalloc(1, sizeof(*map));
	ZVAL_COPY(&map->source, iterable);
	zend_fcc_dup(&map->fcc, &fcc);

	zend_generator_init_native(return_value, execute_data, &zend_test_native_map_funcs, map);
}

static ZEND_FUNCTION(zend_test_native_generator_map)
{
	zend_test_native_generator_map_create(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

static ZEND_METHOD(_ZendTestClass, nativeGeneratorMap)
{
	zend_test_native_generator_map_create(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

typedef struct zend_test_native_range {
	zend_long pos;
	zend_long count;
	zend_long first_key;
	bool has_first_key;
	zval retval;
} zend_test_native_range;

static bool zend_test_native_range_resume(zend_generator *generator, void *data)
{
	zend_test_native_range *range = data;

	if (range->pos < range->count) {
		if (range->pos == 0 && range->has_first_key) {
			ZVAL_LONG(&generator->key, range->first_key);
		}
		ZVAL_LONG(&generator->value, range->pos++);
		return true;
	}

	ZVAL_COPY(&generator->retval, &range->retval);
	return false;
}

static void zend_test_native_range_free(void *data)
{
	zend_test_native_range *range = data;
	zval_ptr_dtor(&range->retval);
	efree(range);
}

static void zend_test_native_range_get_gc(void *data, zend_get_gc_buffer *gc_buffer)
{
	zend_test_native_range *range = data;
	zend_get_gc_buffer_add_zval(gc_buffer, &range->retval);
}

static const zend_native_generator_funcs zend_test_native_range_funcs = {
	zend_test_native_range_resume,
	zend_test_native_range_free,
	zend_test_native_range_get_gc,
	NULL,
};

typedef struct zend_test_native_context {
	/* 0: not started, 1: suspended after yielding "ctx", 2: suspended after
	 * yielding the int the callback returned for an exception thrown in at 1.
	 * The generator is closed instead of entering any other state. */
	int state;
	zend_fcall_info_cache fcc;
} zend_test_native_context;

static bool zend_test_native_context_resume(zend_generator *generator, void *data)
{
	zend_test_native_context *context = data;

	switch (context->state++) {
		case 0:
			ZVAL_STRING(&generator->value, "ctx");
			return true;
		case 1: {
			zval arg;
			ZVAL_NULL(&arg);
			zend_call_known_fcc(&context->fcc, NULL, 1, &arg, NULL);
			if (!EG(exception)) {
				ZVAL_STRING(&generator->retval, "done");
			}
			return false;
		}
		default:
			ZVAL_STRING(&generator->retval, "continued");
			return false;
	}
}

static bool zend_test_native_context_handle_exception(
		zend_generator *generator, void *data, zend_object *exception)
{
	zend_test_native_context *context = data;

	if (context->state++ == 1) {
		zval arg, result;
		ZVAL_OBJ(&arg, exception);
		zend_call_known_fcc(&context->fcc, &result, 1, &arg, NULL);
		if (EG(exception)) {
			return false;
		}
		if (Z_TYPE(result) == IS_TRUE) {
			ZVAL_STRING(&generator->retval, "suppressed");
			return false;
		}
		if (Z_TYPE(result) == IS_LONG) {
			ZVAL_COPY_VALUE(&generator->value, &result);
			return true;
		}
		zval_ptr_dtor(&result);
	}

	GC_ADDREF(exception);
	zend_throw_exception_internal(exception);
	return false;
}

static void zend_test_native_context_free(void *data)
{
	zend_test_native_context *context = data;
	zend_fcc_dtor(&context->fcc);
	efree(context);
}

static void zend_test_native_context_get_gc(void *data, zend_get_gc_buffer *gc_buffer)
{
	zend_test_native_context *context = data;
	zend_get_gc_buffer_add_fcc(gc_buffer, &context->fcc);
}

static const zend_native_generator_funcs zend_test_native_context_funcs = {
	zend_test_native_context_resume,
	zend_test_native_context_free,
	zend_test_native_context_get_gc,
	zend_test_native_context_handle_exception,
};

static ZEND_FUNCTION(zend_test_native_generator_context)
{
	zend_fcall_info fci;
	zend_fcall_info_cache fcc;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_FUNC(fci, fcc)
	ZEND_PARSE_PARAMETERS_END();

	zend_test_native_context *context = ecalloc(1, sizeof(*context));
	zend_fcc_dup(&context->fcc, &fcc);

	zend_generator_init_native(return_value, execute_data, &zend_test_native_context_funcs, context);
}

static ZEND_FUNCTION(zend_test_native_generator_range)
{
	zend_long count;
	zval *retval = NULL;
	zend_long first_key = 0;
	bool first_key_is_null = true;

	ZEND_PARSE_PARAMETERS_START(1, 3)
		Z_PARAM_LONG(count)
		Z_PARAM_OPTIONAL
		Z_PARAM_ZVAL(retval)
		Z_PARAM_LONG_OR_NULL(first_key, first_key_is_null)
	ZEND_PARSE_PARAMETERS_END();

	zend_test_native_range *range = ecalloc(1, sizeof(*range));
	range->count = count;
	range->first_key = first_key;
	range->has_first_key = !first_key_is_null;
	if (retval) {
		ZVAL_COPY(&range->retval, retval);
	} else {
		ZVAL_NULL(&range->retval);
	}

	zend_generator_init_native(return_value, execute_data, &zend_test_native_range_funcs, range);
}

static ZEND_FUNCTION(zend_test_is_pcre_bundled)
{
	ZEND_PARSE_PARAMETERS_NONE();
#ifdef HAVE_BUNDLED_PCRE
	RETURN_TRUE;
#else
	RETURN_FALSE;
#endif
}

#ifdef PHP_WIN32
static ZEND_FUNCTION(zend_test_set_fmode)
{
	bool binary;
	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_BOOL(binary)
	ZEND_PARSE_PARAMETERS_END();

	_fmode = binary ? _O_BINARY : _O_TEXT;
}
#endif

static ZEND_FUNCTION(zend_test_cast_fread)
{
	zval *stream_zv;
	php_stream *stream;
	FILE *fp;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_RESOURCE(stream_zv);
	ZEND_PARSE_PARAMETERS_END();

	php_stream_from_zval(stream, stream_zv);

	if (php_stream_cast(stream, PHP_STREAM_AS_STDIO, (void *) &fp, REPORT_ERRORS) == FAILURE) {
		return;
	}

	size_t size = 10240; /* Must be large enough to trigger the issue */
	char *buf = malloc(size);
	bool bail = false;
	zend_try {
		(void) !fread(buf, 1, size, fp);
	} zend_catch {
		bail = true;
	} zend_end_try();

	free(buf);

	if (bail) {
		zend_bailout();
	}
}

static ZEND_FUNCTION(zend_test_is_zend_ptr)
{
	zend_long addr;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(addr);
	ZEND_PARSE_PARAMETERS_END();

	RETURN_BOOL(is_zend_ptr((void*)addr));
}

static ZEND_FUNCTION(zend_test_log_err_debug)
{
	zend_string *str;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(str);
	ZEND_PARSE_PARAMETERS_END();

	php_log_err_with_severity(ZSTR_VAL(str), LOG_DEBUG);
}

typedef struct _zend_test_object {
	zend_internal_function *tmp_method;
	zend_object std;
} zend_test_object;

static php_stream *zend_test_post_stream = NULL;

/* Give the POST handler a fresh $_POST or $_FILES to fill in. A request parses
 * its body before creating the auto globals, so the handler expects an array
 * that nothing else holds a reference to yet. */
static void zend_test_reset_track_vars(int track_vars, const char *name, size_t name_len)
{
	/* Create the auto global first, so that it is not created, and reset, on
	 * first access after this. */
	zend_is_auto_global_str(name, name_len);

	zval *zv = &PG(http_globals)[track_vars];

	zval_ptr_dtor_nogc(zv);
	array_init(zv);
}

/* Point $_POST or $_FILES at the array the POST handler filled in. */
static void zend_test_publish_track_vars(int track_vars, const char *name, size_t name_len)
{
	zval *zv = &PG(http_globals)[track_vars];

	zend_hash_str_update(&EG(symbol_table), name, name_len, zv);
	Z_ADDREF_P(zv);
}

static size_t zend_test_read_post(char *buffer, size_t count_bytes)
{
	ssize_t read_bytes = php_stream_read(zend_test_post_stream, buffer, count_bytes);

	return read_bytes > 0 ? (size_t) read_bytes : 0;
}

/* Run the POST handler registered for the content type over the contents of a
 * stream, as if that stream were the body of the current request. */
static ZEND_FUNCTION(zend_test_handle_post_data)
{
	zval *stream_zv;
	char *content_type;
	size_t content_type_len;
	zend_long content_length;
	php_stream *stream;

	ZEND_PARSE_PARAMETERS_START(3, 3)
		Z_PARAM_RESOURCE(stream_zv);
		Z_PARAM_STRING(content_type, content_type_len);
		Z_PARAM_LONG(content_length);
	ZEND_PARSE_PARAMETERS_END();

	php_stream_from_zval(stream, stream_zv);

	zend_test_reset_track_vars(TRACK_VARS_POST, ZEND_STRL("_POST"));
	zend_test_reset_track_vars(TRACK_VARS_FILES, ZEND_STRL("_FILES"));

	/* Tear down what a previous call set up, as the request shutdown would. */
	if (SG(rfc1867_uploaded_files)) {
		destroy_uploaded_files_hash();
	}

	php_stream *old_stream = zend_test_post_stream;
	size_t (*old_read_post)(char *buffer, size_t count_bytes) = sapi_module.read_post;
	sapi_request_info old_request_info = SG(request_info);
	int64_t old_read_post_bytes = SG(read_post_bytes);
	unsigned char old_post_read = SG(post_read);

	zend_test_post_stream = stream;
	sapi_module.read_post = zend_test_read_post;
	/* php_default_post_reader() insists on a request method. */
	SG(request_info).request_method = "POST";
	SG(request_info).content_type = content_type;
	SG(request_info).content_length = content_length;
	SG(request_info).content_type_dup = NULL;
	SG(request_info).post_entry = NULL;
	SG(request_info).request_body = NULL;
	SG(read_post_bytes) = 0;
	SG(post_read) = 0;

	bool bailed_out = false;

	zend_try {
		/* Pick the post handler for the content type, read the body, then run
		 * the handler over it. Anything else is swallowed by the default post
		 * reader, as it would be during a request. */
		sapi_read_post_data();
		sapi_handle_post(&PG(http_globals)[TRACK_VARS_POST]);
	} zend_catch {
		bailed_out = true;
	} zend_end_try();

	zend_test_publish_track_vars(TRACK_VARS_POST, ZEND_STRL("_POST"));
	zend_test_publish_track_vars(TRACK_VARS_FILES, ZEND_STRL("_FILES"));

	if (SG(request_info).request_body) {
		php_stream_close(SG(request_info).request_body);
	}
	if (SG(request_info).content_type_dup) {
		efree(SG(request_info).content_type_dup);
	}

	zend_test_post_stream = old_stream;
	sapi_module.read_post = old_read_post;
	SG(request_info) = old_request_info;
	SG(read_post_bytes) = old_read_post_bytes;
	SG(post_read) = old_post_read;

	if (bailed_out) {
		zend_bailout();
	}
}

static ZEND_FUNCTION(zend_new_singleton_array)
{
	ZEND_PARSE_PARAMETERS_NONE();

	array_init_singleton(return_value);
}

static ZEND_FUNCTION(zend_test_set_local_var)
{
	zend_string *name;
	zval *value;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_STR(name)
		Z_PARAM_ZVAL(value)
	ZEND_PARSE_PARAMETERS_END();

	Z_TRY_ADDREF_P(value);
	if (zend_set_local_var(name, value, false) == FAILURE) {
		zval_ptr_dtor(value);
		RETURN_FALSE;
	}
	RETURN_TRUE;
}

static zend_object *zend_test_class_new(zend_class_entry *class_type)
{
	zend_test_object *intern = zend_object_alloc(sizeof(zend_test_object), class_type);
	zend_object_std_init(&intern->std, class_type);
	object_properties_init(&intern->std, class_type);
	return &intern->std;
}

static void zend_test_class_free_obj(zend_object *object)
{
	zend_test_object *intern = ZEND_CONTAINER_OF(object, zend_test_object, std);

	if (intern->tmp_method) {
		zend_internal_function *func = intern->tmp_method;
		intern->tmp_method = NULL;
		zend_string_release_ex(func->function_name, 0);
		zend_free_internal_arg_info(func, false);
		efree(func);
	}

	zend_object_std_dtor(object);
}

static zend_function *zend_test_class_method_get(zend_object **object, zend_string *name, const zval *key)
{
	zend_test_object *intern = ZEND_CONTAINER_OF(*object, zend_test_object, std);

	if (zend_string_equals_literal_ci(name, "test")) {
		zend_internal_function *fptr;

		if (EXPECTED(EG(trampoline).common.function_name == NULL)) {
			fptr = (zend_internal_function *) &EG(trampoline);
		} else {
			fptr = emalloc(sizeof(zend_internal_function));
	    }
		memset(fptr, 0, sizeof(zend_internal_function));
		fptr->type = ZEND_INTERNAL_FUNCTION;
		fptr->num_args = 0;
		fptr->scope = (*object)->ce;
		fptr->fn_flags = ZEND_ACC_CALL_VIA_HANDLER;
		fptr->fn_flags2 = 0;
		fptr->function_name = zend_string_copy(name);
		fptr->handler = ZEND_FN(zend_test_func);
		fptr->doc_comment = NULL;

		return (zend_function*)fptr;
	} else if (zend_string_equals_literal_ci(name, "testTmpMethodWithArgInfo")) {
		if (intern->tmp_method) {
			return (zend_function*)intern->tmp_method;
		}

		const zend_function_entry *entry = &class_ZendTestTmpMethods_methods[0];
		zend_internal_function *fptr = emalloc(sizeof(zend_internal_function));
		memset(fptr, 0, sizeof(zend_internal_function));
		fptr->type = ZEND_INTERNAL_FUNCTION;
		fptr->handler = entry->handler;
		fptr->function_name = zend_string_init(entry->fname, strlen(entry->fname), false);
		fptr->scope = intern->std.ce;
		fptr->prototype = NULL;
		fptr->T = ZEND_OBSERVER_ENABLED;
		fptr->fn_flags = ZEND_ACC_PUBLIC | ZEND_ACC_NEVER_CACHE;

		zend_internal_function_info *info = (zend_internal_function_info*)entry->arg_info;

		uint32_t num_arg_info = 1 + entry->num_args;
		zend_arg_info *arg_info = safe_emalloc(num_arg_info, sizeof(zend_arg_info), 0);
		for (uint32_t i = 0; i < num_arg_info; i++) {
			zend_convert_internal_arg_info(&arg_info[i], &entry->arg_info[i], i == 0, false);
		}

		fptr->arg_info = arg_info + 1;
		fptr->num_args = entry->num_args;
		if (info->required_num_args == (uint32_t)-1) {
			fptr->required_num_args = entry->num_args;
		} else {
			fptr->required_num_args = info->required_num_args;
		}

		intern->tmp_method = fptr;

		return (zend_function*)fptr;
	}
	return zend_std_get_method(object, name, key);
}

static zend_function *zend_test_class_static_method_get(zend_class_entry *ce, zend_string *name)
{
	if (zend_string_equals_literal_ci(name, "test")) {
		zend_internal_function *fptr;

		if (EXPECTED(EG(trampoline).common.function_name == NULL)) {
			fptr = (zend_internal_function *) &EG(trampoline);
		} else {
			fptr = emalloc(sizeof(zend_internal_function));
		}
		memset(fptr, 0, sizeof(zend_internal_function));
		fptr->type = ZEND_INTERNAL_FUNCTION;
		fptr->num_args = 0;
		fptr->scope = ce;
		fptr->fn_flags = ZEND_ACC_CALL_VIA_HANDLER|ZEND_ACC_STATIC;
		fptr->fn_flags2 = 0;
		fptr->function_name = zend_string_copy(name);
		fptr->handler = ZEND_FN(zend_test_func);
		fptr->doc_comment = NULL;

		return (zend_function*)fptr;
	}
	return zend_std_get_static_method(ce, name, NULL);
}

zend_string *zend_attribute_validate_zendtestattribute(zend_attribute *attr, uint32_t target, zend_class_entry *scope)
{
	if (target != ZEND_ATTRIBUTE_TARGET_CLASS) {
		return ZSTR_INIT_LITERAL("Only classes can be marked with #[ZendTestAttribute]", 0);
	}
	return NULL;
}

static ZEND_METHOD(_ZendTestClass, __toString)
{
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_EMPTY_STRING();
}

/* Internal function returns bool, we return int. */
static ZEND_METHOD(_ZendTestClass, is_object)
{
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_LONG(42);
}

static ZEND_METHOD(_ZendTestClass, returnsStatic) {
	ZEND_PARSE_PARAMETERS_NONE();
	object_init_ex(return_value, zend_get_called_scope(execute_data));
}

static ZEND_METHOD(_ZendTestClass, returnsThrowable)
{
	ZEND_PARSE_PARAMETERS_NONE();
	zend_throw_error(NULL, "Dummy");
}

static ZEND_METHOD(_ZendTestClass, variadicTest) {
	int      argc, i;
	zval    *args = NULL;

	ZEND_PARSE_PARAMETERS_START(0, -1)
		Z_PARAM_VARIADIC('*', args, argc)
	ZEND_PARSE_PARAMETERS_END();

	for (i = 0; i < argc; i++) {
		zval *arg = args + i;

		if (Z_TYPE_P(arg) == IS_STRING) {
			continue;
		}
		if (Z_TYPE_P(arg) == IS_OBJECT && instanceof_function(Z_OBJ_P(arg)->ce, zend_ce_iterator)) {
			continue;
		}

		zend_argument_type_error(i + 1, "must be of class Iterator or a string, %s given", zend_zval_type_name(arg));
		RETURN_THROWS();
	}

	object_init_ex(return_value, zend_get_called_scope(execute_data));
}

ZEND_METHOD(ZendTestTmpMethods, testTmpMethodWithArgInfo)
{
	zend_object *obj;
	zend_string *str;

	ZEND_PARSE_PARAMETERS_START(0, 2);
		Z_PARAM_OPTIONAL;
		Z_PARAM_OBJ_OR_NULL(obj);
		Z_PARAM_STR(str);
	ZEND_PARSE_PARAMETERS_END();
}

static ZEND_METHOD(_ZendTestChildClass, returnsThrowable)
{
	ZEND_PARSE_PARAMETERS_NONE();
	zend_throw_error(NULL, "Dummy");
}

static ZEND_METHOD(ZendAttributeTest, testMethod)
{
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_TRUE;
}

static ZEND_METHOD(_ZendTestTrait, testMethod)
{
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_TRUE;
}

static ZEND_METHOD(_ZendTestTraitForInternalClass, traitMethod)
{
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_LONG(789);
}

static ZEND_METHOD(_ZendTestTraitForInternalClass2, traitMethod2)
{
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_LONG(101);
}

static ZEND_METHOD(ZendTestNS_Foo, method)
{
	ZEND_PARSE_PARAMETERS_NONE();

	RETURN_LONG(0);
}

static ZEND_METHOD(ZendTestNS_UnlikelyCompileError, method)
{
	ZEND_PARSE_PARAMETERS_NONE();

	RETURN_NULL();
}

static ZEND_METHOD(ZendTestNS_NotUnlikelyCompileError, method)
{
	ZEND_PARSE_PARAMETERS_NONE();

	RETURN_NULL();
}

static ZEND_METHOD(ZendTestNS2_Foo, method)
{
	ZEND_PARSE_PARAMETERS_NONE();
}

static ZEND_METHOD(ZendTestNS2_ZendSubNS_Foo, method)
{
	ZEND_PARSE_PARAMETERS_NONE();
}

static ZEND_METHOD(ZendTestParameterAttribute, __construct)
{
	zend_string *parameter;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(parameter)
	ZEND_PARSE_PARAMETERS_END();

	ZVAL_STR_COPY(OBJ_PROP_NUM(Z_OBJ_P(ZEND_THIS), 0), parameter);
}

static ZEND_METHOD(ZendTestPropertyAttribute, __construct)
{
	zend_string *parameter;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(parameter)
	ZEND_PARSE_PARAMETERS_END();

	ZVAL_STR_COPY(OBJ_PROP_NUM(Z_OBJ_P(ZEND_THIS), 0), parameter);
}

static ZEND_METHOD(ZendTestAttributeWithArguments, __construct)
{
	zval *arg;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_ZVAL(arg)
	ZEND_PARSE_PARAMETERS_END();

	zend_string *property_name = zend_string_init("arg", strlen("arg"), 0);
	zend_update_property_ex(zend_test_attribute_with_arguments, Z_OBJ_P(ZEND_THIS), property_name, arg);
	zend_string_release(property_name);
}

static ZEND_METHOD(ZendTestClassWithMethodWithParameterAttribute, no_override)
{
	zend_string *parameter;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(parameter)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_LONG(2);
}

static ZEND_METHOD(ZendTestClassWithMethodWithParameterAttribute, override)
{
	zend_string *parameter;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(parameter)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_LONG(3);
}

static ZEND_METHOD(ZendTestChildClassWithMethodWithParameterAttribute, override)
{
	zend_string *parameter;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(parameter)
	ZEND_PARSE_PARAMETERS_END();

	RETURN_LONG(4);
}

static ZEND_METHOD(ZendTestForbidDynamicCall, call)
{
	ZEND_PARSE_PARAMETERS_NONE();

	zend_forbid_dynamic_call();
}

static ZEND_METHOD(ZendTestForbidDynamicCall, callStatic)
{
	ZEND_PARSE_PARAMETERS_NONE();

	zend_forbid_dynamic_call();
}

static ZEND_METHOD(_ZendTestMagicCall, __call)
{
	zend_string *name;
	zval *arguments;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_STR(name)
		Z_PARAM_ARRAY(arguments)
	ZEND_PARSE_PARAMETERS_END();

	zval name_zv;
	ZVAL_STR(&name_zv, name);

	zend_string_addref(name);
	Z_TRY_ADDREF_P(arguments);
	RETURN_ARR(zend_new_pair(&name_zv, arguments));
}

static ZEND_METHOD(_ZendTestMagicCallForward, __call)
{
	zend_string *name;
	zval *arguments;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_STR(name)
		Z_PARAM_ARRAY(arguments)
	ZEND_PARSE_PARAMETERS_END();

	ZEND_IGNORE_VALUE(arguments);

	zval func, rv;
	ZVAL_STR(&func, name);
	call_user_function(NULL, NULL, &func, &rv, 0, NULL);

	ZVAL_COPY_DEREF(return_value, &rv);
	zval_ptr_dtor(&rv);
}

static void (*zend_test_prev_interrupt_function)(zend_execute_data *execute_data);

/* The VM clears EG(vm_interrupt) before calling this, so setting it again
 * leaves an interrupt pending at all times. The VM must still make progress. */
static void zend_test_rearm_interrupt_function(zend_execute_data *execute_data)
{
	atomic_store(&EG(vm_interrupt), true);

	if (zend_test_prev_interrupt_function) {
		zend_test_prev_interrupt_function(execute_data);
	}
}

PHP_INI_BEGIN()
	PHP_INI_ENTRY("zend_test.register_system_entropy", "0", PHP_INI_SYSTEM, NULL)
	STD_PHP_INI_BOOLEAN("zend_test.replace_zend_execute_ex", "0", PHP_INI_SYSTEM, OnUpdateBool, replace_zend_execute_ex, zend_zend_test_globals, zend_test_globals)
	STD_PHP_INI_BOOLEAN("zend_test.register_passes", "0", PHP_INI_SYSTEM, OnUpdateBool, register_passes, zend_zend_test_globals, zend_test_globals)
	STD_PHP_INI_BOOLEAN("zend_test.rearm_vm_interrupt", "0", PHP_INI_SYSTEM, OnUpdateBool, rearm_vm_interrupt, zend_zend_test_globals, zend_test_globals)
	STD_PHP_INI_BOOLEAN("zend_test.print_stderr_mshutdown", "0", PHP_INI_SYSTEM, OnUpdateBool, print_stderr_mshutdown, zend_zend_test_globals, zend_test_globals)
#ifdef HAVE_COPY_FILE_RANGE
	STD_PHP_INI_ENTRY("zend_test.limit_copy_file_range", "-1", PHP_INI_ALL, OnUpdateLong, limit_copy_file_range, zend_zend_test_globals, zend_test_globals)
#endif
	STD_PHP_INI_ENTRY("zend_test.quantity_value", "0", PHP_INI_ALL, OnUpdateLong, quantity_value, zend_zend_test_globals, zend_test_globals)
	STD_PHP_INI_ENTRY("zend_test.str_test", "", PHP_INI_ALL, OnUpdateStr, str_test, zend_zend_test_globals, zend_test_globals)
	STD_PHP_INI_ENTRY("zend_test.not_empty_str_test", "val", PHP_INI_ALL, OnUpdateStrNotEmpty, not_empty_str_test, zend_zend_test_globals, zend_test_globals)
	STD_PHP_INI_BOOLEAN("zend_test.observe_opline_in_zendmm", "0", PHP_INI_ALL, OnUpdateZendTestObserveOplineInZendMM, observe_opline_in_zendmm, zend_zend_test_globals, zend_test_globals)
	STD_PHP_INI_BOOLEAN("zend_test.warn_on_startup", "0", PHP_INI_SYSTEM, OnUpdateZendTestWarnOnStartup, warn_on_startup, zend_zend_test_globals, zend_test_globals)
PHP_INI_END()

void (*old_zend_execute_ex)(zend_execute_data *execute_data);
static void custom_zend_execute_ex(zend_execute_data *execute_data)
{
	old_zend_execute_ex(execute_data);
}

static void le_throwing_resource_dtor(zend_resource *rsrc)
{
	zend_throw_exception(NULL, "Throwing resource destructor called", 0);
}

static ZEND_METHOD(_ZendTestClass, takesUnionType)
{
	zend_object *obj;
	ZEND_PARSE_PARAMETERS_START(1, 1);
		Z_PARAM_OBJ(obj)
	ZEND_PARSE_PARAMETERS_END();
	// we have to perform type-checking to avoid arginfo/zpp mismatch error
	bool type_matches = (
		instanceof_function(obj->ce, zend_standard_class_def)
		||
		instanceof_function(obj->ce, zend_ce_iterator)
	);
	if (!type_matches) {
		zend_string *ty = zend_type_to_string(execute_data->func->internal_function.arg_info->type);
		zend_argument_type_error(1, "must be of type %pS, %pS given", ty, obj->ce->name);
		zend_string_release(ty);
		RETURN_THROWS();
	}

	RETURN_NULL();
}

// Returns a newly allocated DNF type `Iterator|(Traversable&Countable)`.
//
// We need to generate it "manually" because gen_stubs.php does not support codegen for DNF types ATM.
static zend_type create_test_dnf_type(void) {
	zend_string *class_Iterator = zend_string_init_interned("Iterator", sizeof("Iterator") - 1, true);
	zend_alloc_ce_cache(class_Iterator);
	zend_string *class_Traversable = ZSTR_KNOWN(ZEND_STR_TRAVERSABLE);
	zend_string *class_Countable = zend_string_init_interned("Countable", sizeof("Countable") - 1, true);
	zend_alloc_ce_cache(class_Countable);
	//
	zend_type_list *intersection_list = malloc(ZEND_TYPE_LIST_SIZE(2));
	intersection_list->num_types = 2;
	intersection_list->types[0] = (zend_type) ZEND_TYPE_INIT_CLASS(class_Traversable, 0, 0);
	intersection_list->types[1] = (zend_type) ZEND_TYPE_INIT_CLASS(class_Countable, 0, 0);
	zend_type_list *union_list = malloc(ZEND_TYPE_LIST_SIZE(2));
	union_list->num_types = 2;
	union_list->types[0] = (zend_type) ZEND_TYPE_INIT_CLASS(class_Iterator, 0, 0);
	union_list->types[1] = (zend_type) ZEND_TYPE_INIT_INTERSECTION(intersection_list, 0);
	return (zend_type) ZEND_TYPE_INIT_UNION(union_list, 0);
}

static void register_ZendTestClass_dnf_property(zend_class_entry *ce) {
	zend_string *prop_name = zend_string_init_interned("dnfProperty", sizeof("dnfProperty") - 1, true);
	zval default_value;
	ZVAL_UNDEF(&default_value);
	zend_type type = create_test_dnf_type();
	zend_declare_typed_property(ce, prop_name, &default_value, ZEND_ACC_PUBLIC, NULL, type);
}

// arg_info for `zend_test_internal_dnf_arguments`
// The types are upgraded to DNF types in `register_dynamic_function_entries()`
static zend_internal_arg_info arginfo_zend_test_internal_dnf_arguments[] = {
	// first entry is a zend_internal_function_info (see zend_compile.h): {argument_count, return_type, unused}
	{(const char*)(uintptr_t)(1), {0}, NULL},
	{"arg", {0}, NULL}
};

static ZEND_NAMED_FUNCTION(zend_test_internal_dnf_arguments)
{
	zend_object *obj;
	ZEND_PARSE_PARAMETERS_START(1, 1);
		Z_PARAM_OBJ(obj)
	ZEND_PARSE_PARAMETERS_END();
	// we have to perform type-checking to avoid arginfo/zpp mismatch error
	bool type_matches = (
		instanceof_function(obj->ce, zend_ce_iterator)
		|| (
			instanceof_function(obj->ce, zend_ce_traversable)
			&& instanceof_function(obj->ce, zend_ce_countable)
		)
	);
	if (!type_matches) {
		zend_string *ty = zend_type_to_string(arginfo_zend_test_internal_dnf_arguments[1].type);
		zend_argument_type_error(1, "must be of type %pS, %pS given", ty, obj->ce->name);
		zend_string_release(ty);
		RETURN_THROWS();
	}

	RETURN_OBJ_COPY(obj);
}

static const zend_function_entry dynamic_function_entries[] = {
	{
		.fname = "zend_test_internal_dnf_arguments",
		.handler = zend_test_internal_dnf_arguments,
		.arg_info = arginfo_zend_test_internal_dnf_arguments,
		.num_args = 1,
		.flags = 0,
	},
	ZEND_FE_END,
};

static void register_dynamic_function_entries(int module_type) {
	// return-type is at index 0
	arginfo_zend_test_internal_dnf_arguments[0].type = create_test_dnf_type();
	arginfo_zend_test_internal_dnf_arguments[1].type = create_test_dnf_type();
	//
	zend_register_functions(NULL, dynamic_function_entries, NULL, module_type);
}

PHP_MINIT_FUNCTION(zend_test)
{
	register_dynamic_function_entries(type);

	zend_test_interface = register_class__ZendTestInterface();

	zend_test_class = register_class__ZendTestClass(zend_test_interface);
	register_ZendTestClass_dnf_property(zend_test_class);
	zend_test_class->create_object = zend_test_class_new;
	zend_test_class->get_static_method = zend_test_class_static_method_get;
	zend_test_class->default_object_handlers = &zend_test_class_handlers;

	zend_test_child_class = register_class__ZendTestChildClass(zend_test_class);

	memcpy(&zend_test_class_handlers, &std_object_handlers, sizeof(zend_object_handlers));
	zend_test_class_handlers.get_method = zend_test_class_method_get;
	zend_test_class_handlers.clone_obj = NULL;
	zend_test_class_handlers.free_obj = zend_test_class_free_obj;
	zend_test_class_handlers.offset = offsetof(zend_test_object, std);

	zend_test_gen_stub_flag_compatibility_test = register_class_ZendTestGenStubFlagCompatibilityTest();

	zend_attribute_test_class = register_class_ZendAttributeTest();

	zend_test_trait = register_class__ZendTestTrait();
	zend_test_trait_for_internal_class = register_class__ZendTestTraitForInternalClass();
	zend_test_trait_for_internal_class2 = register_class__ZendTestTraitForInternalClass2();
	zend_test_class_with_traits = register_class__ZendTestClassWithTraits(zend_test_trait_for_internal_class, zend_test_trait_for_internal_class2);

	register_test_symbols(module_number);

	zend_test_attribute = register_class_ZendTestAttribute();
	{
		zend_internal_attribute *attr = zend_mark_internal_attribute(zend_test_attribute);
		attr->validator = zend_attribute_validate_zendtestattribute;
	}

	zend_test_repeatable_attribute = register_class_ZendTestRepeatableAttribute();
	zend_mark_internal_attribute(zend_test_repeatable_attribute);

	zend_test_parameter_attribute = register_class_ZendTestParameterAttribute();
	zend_mark_internal_attribute(zend_test_parameter_attribute);

	zend_test_property_attribute = register_class_ZendTestPropertyAttribute();
	zend_mark_internal_attribute(zend_test_property_attribute);

	zend_test_attribute_with_arguments = register_class_ZendTestAttributeWithArguments();
	zend_mark_internal_attribute(zend_test_attribute_with_arguments);

	zend_test_class_with_method_with_parameter_attribute = register_class_ZendTestClassWithMethodWithParameterAttribute();
	zend_test_child_class_with_method_with_parameter_attribute = register_class_ZendTestChildClassWithMethodWithParameterAttribute(zend_test_class_with_method_with_parameter_attribute);

	zend_test_class_with_property_attribute = register_class_ZendTestClassWithPropertyAttribute();
	{
		zend_property_info *prop_info = zend_hash_str_find_ptr(&zend_test_class_with_property_attribute->properties_info, "attributed", sizeof("attributed") - 1);
		zend_add_property_attribute(zend_test_class_with_property_attribute, prop_info, zend_test_attribute->name, 0);
	}

	zend_test_forbid_dynamic_call = register_class_ZendTestForbidDynamicCall();

	zend_test_ns_foo_class = register_class_ZendTestNS_Foo();
	zend_test_ns_unlikely_compile_error_class = register_class_ZendTestNS_UnlikelyCompileError();
	zend_test_ns_not_unlikely_compile_error_class = register_class_ZendTestNS_NotUnlikelyCompileError();
	zend_test_ns_bar_class = register_class_ZendTestNS_Bar();
	zend_test_ns2_foo_class = register_class_ZendTestNS2_Foo();
	zend_test_ns2_ns_foo_class = register_class_ZendTestNS2_ZendSubNS_Foo();

	zend_test_unit_enum = register_class_ZendTestUnitEnum();
	zend_test_string_enum = register_class_ZendTestStringEnum();
	zend_test_int_enum = register_class_ZendTestIntEnum();
	zend_test_enum_with_interface = register_class_ZendTestEnumWithInterface(zend_test_interface);

	zend_test_magic_call = register_class__ZendTestMagicCall();

	register_class__ZendTestMagicCallForward();

	zend_register_functions(NULL, ext_function_legacy, NULL, EG(current_module)->type);

	// Loading via dl() not supported with the observer API
	if (type != MODULE_TEMPORARY) {
		REGISTER_INI_ENTRIES();
		if (zend_ini_bool_literal("zend_test.register_system_entropy") &&
			zend_add_system_entropy("zend_test", "test", ZEND_STRL("test entropy")) == FAILURE) {
			php_error_docref(NULL, E_WARNING, "Failed to register system entropy");
		}
	} else {
		(void)ini_entries;
	}

	if (ZT_G(replace_zend_execute_ex)) {
		old_zend_execute_ex = zend_execute_ex;
		zend_execute_ex = custom_zend_execute_ex;
	}

	if (ZT_G(register_passes)) {
		zend_optimizer_register_pass(pass1);
		zend_optimizer_register_pass(pass2);
	}

	if (ZT_G(rearm_vm_interrupt)) {
		zend_test_prev_interrupt_function = zend_interrupt_function;
		zend_interrupt_function = zend_test_rearm_interrupt_function;
	}

	zend_test_observer_init(INIT_FUNC_ARGS_PASSTHRU);
	zend_test_mm_custom_handlers_minit(INIT_FUNC_ARGS_PASSTHRU);
	zend_test_fiber_init();
	zend_test_iterators_init();
	zend_test_object_handlers_init();

	le_throwing_resource = zend_register_list_destructors_ex(le_throwing_resource_dtor, NULL, "throwing resource", module_number);

	return SUCCESS;
}

PHP_MSHUTDOWN_FUNCTION(zend_test)
{
	if (type != MODULE_TEMPORARY) {
		UNREGISTER_INI_ENTRIES();
	}

	zend_test_observer_shutdown(SHUTDOWN_FUNC_ARGS_PASSTHRU);

	if (zend_interrupt_function == zend_test_rearm_interrupt_function) {
		zend_interrupt_function = zend_test_prev_interrupt_function;
		zend_test_prev_interrupt_function = NULL;
	}

	if (ZT_G(print_stderr_mshutdown)) {
		fprintf(stderr, "[zend_test] MSHUTDOWN\n");
	}

	return SUCCESS;
}

PHP_RINIT_FUNCTION(zend_test)
{
	ALLOC_HASHTABLE(ZT_G(global_weakmap));
	zend_hash_init(ZT_G(global_weakmap), 8, NULL, ZVAL_PTR_DTOR, 0);
	ZT_G(observer_nesting_depth) = 0;
	ZT_G(observer_throw_on_vm_interrupt) = false;
	zend_test_mm_custom_handlers_rinit();

	if (ZT_G(rearm_vm_interrupt)) {
		atomic_store(&EG(vm_interrupt), true);
	}

	return SUCCESS;
}

PHP_RSHUTDOWN_FUNCTION(zend_test)
{
	zend_weakrefs_hash_destroy(ZT_G(global_weakmap));
	FREE_HASHTABLE(ZT_G(global_weakmap));

	if (ZT_G(zend_test_heap))  {
		free(ZT_G(zend_test_heap));
		ZT_G(zend_test_heap) = NULL;
		zend_mm_set_heap(ZT_G(zend_orig_heap));
	}

	zend_test_mm_custom_handlers_rshutdown();
	return SUCCESS;
}

static PHP_GINIT_FUNCTION(zend_test)
{
#if defined(COMPILE_DL_ZEND_TEST) && defined(ZTS)
	ZEND_TSRMLS_CACHE_UPDATE();
#endif
	memset(zend_test_globals, 0, sizeof(*zend_test_globals));

	zend_test_observer_ginit(zend_test_globals);
}

static PHP_GSHUTDOWN_FUNCTION(zend_test)
{
	zend_test_observer_gshutdown(zend_test_globals);
	zend_test_reset_heap(zend_test_globals);
}

PHP_MINFO_FUNCTION(zend_test)
{
	php_info_print_table_start();
	php_info_print_table_row(2, "zend_test extension", "enabled");
	php_info_print_table_end();

	DISPLAY_INI_ENTRIES();
}

static PHP_CINIT_FUNCTION(zend_test)
{
	ZT_G(child_init_count)++;
}

zend_module_entry zend_test_module_entry = {
	STANDARD_MODULE_HEADER,
	"zend_test",
	ext_functions,
	PHP_MINIT(zend_test),
	PHP_MSHUTDOWN(zend_test),
	PHP_RINIT(zend_test),
	PHP_RSHUTDOWN(zend_test),
	PHP_MINFO(zend_test),
	PHP_ZEND_TEST_VERSION,
	PHP_MODULE_GLOBALS_EX(zend_test),
	PHP_GINIT(zend_test),
	PHP_GSHUTDOWN(zend_test),
	NULL,
	STANDARD_MODULE_PROPERTIES_EX,
	.child_init_func = PHP_CINIT(zend_test)
};

#ifdef COMPILE_DL_ZEND_TEST
# ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
# endif
ZEND_GET_MODULE(zend_test)
#endif

/* The important part here is the ZEND_FASTCALL. */
PHP_ZEND_TEST_API int ZEND_FASTCALL bug78270(const char *str, size_t str_len)
{
	char * copy = zend_strndup(str, str_len);
	int r = (int) ZEND_ATOL(copy);
	free(copy);
	return r;
}

PHP_ZEND_TEST_API struct bug79096 bug79096(void)
{
	struct bug79096 b;

	b.a = 1;
	b.b = 1;
	return b;
}

PHP_ZEND_TEST_API void bug79532(off_t *array, size_t elems)
{
	for (size_t i = 0; i < elems; i++) {
		array[i] = i;
	}
}

PHP_ZEND_TEST_API int *(*bug79177_cb)(void);
void bug79177(void)
{
	bug79177_cb();
}

typedef struct bug80847_01 {
	uint64_t b;
	double c;
} bug80847_01;
typedef struct bug80847_02 {
	bug80847_01 a;
} bug80847_02;

PHP_ZEND_TEST_API bug80847_02 ffi_bug80847(bug80847_02 s) {
	s.a.b += 10;
	s.a.c -= 10.0;
	return s;
}

PHP_ZEND_TEST_API void (*bug_gh9090_void_none_ptr)(void) = NULL;
PHP_ZEND_TEST_API void (*bug_gh9090_void_int_char_ptr)(int, char *) = NULL;
PHP_ZEND_TEST_API void (*bug_gh9090_void_int_char_var_ptr)(int, char *, ...) = NULL;
PHP_ZEND_TEST_API void (*bug_gh9090_void_char_int_ptr)(char *, int) = NULL;
PHP_ZEND_TEST_API int (*bug_gh9090_int_int_char_ptr)(int, char *) = NULL;

PHP_ZEND_TEST_API void bug_gh9090_void_none(void) {
    php_printf("bug_gh9090_none\n");
}

PHP_ZEND_TEST_API void bug_gh9090_void_int_char(int i, char *s) {
    php_printf("bug_gh9090_int_char %d %s\n", i, s);
}

PHP_ZEND_TEST_API void bug_gh9090_void_int_char_var(int i, char *fmt, ...) {
    va_list args;
    char *buffer;

    va_start(args, fmt);

    zend_vspprintf(&buffer, 0, fmt, args);
    php_printf("bug_gh9090_void_int_char_var %s\n", buffer);
    efree(buffer);

    va_end(args);
}

PHP_ZEND_TEST_API int gh11934b_ffi_var_test_cdata;

enum bug_gh16013_enum {
	BUG_GH16013_A = 1,
	BUG_GH16013_B = 2,
};

struct bug_gh16013_int_struct {
	int field;
};

PHP_ZEND_TEST_API char bug_gh16013_return_char(void) {
	return 'A';
}

PHP_ZEND_TEST_API bool bug_gh16013_return_bool(void) {
	return true;
}

PHP_ZEND_TEST_API short bug_gh16013_return_short(void) {
	return 12345;
}

PHP_ZEND_TEST_API int bug_gh16013_return_int(void) {
	return 123456789;
}

PHP_ZEND_TEST_API enum bug_gh16013_enum bug_gh16013_return_enum(void) {
	return BUG_GH16013_B;
}

PHP_ZEND_TEST_API struct bug_gh16013_int_struct bug_gh16013_return_struct(void) {
	struct bug_gh16013_int_struct ret;
	ret.field = 123456789;
	return ret;
}

#ifdef HAVE_COPY_FILE_RANGE
/**
 * This function allows us to simulate early return of copy_file_range by setting the limit_copy_file_range ini setting.
 */
#ifdef __MUSL__
typedef off_t off64_t;
#endif
PHP_ZEND_TEST_API ssize_t copy_file_range(int fd_in, off64_t *off_in, int fd_out, off64_t *off_out, size_t len, unsigned int flags)
{
	ssize_t (*original_copy_file_range)(int, off64_t *, int, off64_t *, size_t, unsigned int) = dlsym(RTLD_NEXT, "copy_file_range");
	if (ZT_G(limit_copy_file_range) >= Z_L(0) && ZT_G(limit_copy_file_range) < len) {
		len = ZT_G(limit_copy_file_range);
	}
	return original_copy_file_range(fd_in, off_in, fd_out, off_out, len, flags);
}
#endif


static PHP_FUNCTION(zend_test_create_throwing_resource)
{
	ZEND_PARSE_PARAMETERS_NONE();
	zend_resource *res = zend_register_resource(NULL, le_throwing_resource);
	ZVAL_RES(return_value, res);
}

static PHP_FUNCTION(zend_test_compile_to_ast)
{
	zend_string *str;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(str)
	ZEND_PARSE_PARAMETERS_END();

	zend_arena *ast_arena;
	zend_ast *ast = zend_compile_string_to_ast(str, &ast_arena, ZSTR_EMPTY_ALLOC());
	if (!ast) {
		RETURN_THROWS();
	}

	zend_string *result = zend_ast_export("", ast, "");

	zend_ast_destroy(ast);
	zend_arena_destroy(ast_arena);

	RETVAL_STR(result);
}

static PHP_FUNCTION(zend_test_gh18756)
{
	ZEND_PARSE_PARAMETERS_NONE();

	zend_mm_heap *heap = zend_mm_startup();
	zend_mm_gc(heap);
	zend_mm_gc(heap);
	zend_mm_shutdown(heap, true, false);
}

static PHP_FUNCTION(zend_test_opcache_preloading)
{
	ZEND_PARSE_PARAMETERS_NONE();

	RETURN_BOOL(opcache_preloading());
}

static PHP_FUNCTION(zend_test_gh19792)
{
	ZEND_PARSE_PARAMETERS_NONE();

	RETVAL_STRING("this is a non-interned string");
	zend_error(E_WARNING, "a warning");
	zend_throw_error(NULL, "an exception");
}

static PHP_FUNCTION(zend_test_set_request_value)
{
	zend_long new_value;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_LONG(new_value)
	ZEND_PARSE_PARAMETERS_END();

	zend_long old_value = ZT_G(request_value);
	ZT_G(request_value) = new_value;

	RETURN_LONG(old_value);
}

static PHP_FUNCTION(zend_test_error_unwind)
{
	zend_long error_type;
	zend_string *error_msg;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(error_type)
		Z_PARAM_STR(error_msg)
	ZEND_PARSE_PARAMETERS_END();

	if (!error_type || (error_type & ~E_FATAL_ERRORS)) {
		zend_argument_value_error(1, "must a fatal error type");
		RETURN_THROWS();
	}

	zend_error_unwind(error_type, "%s", ZSTR_VAL(error_msg));
}

static PHP_FUNCTION(zend_test_error_unwind_frameless)
{
	zif_zend_test_error_unwind(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_FRAMELESS_FUNCTION(zend_test_error_unwind_frameless, 2)
{
	zend_long error_type;
	zend_string *error_msg;
	zval error_msg_tmp;

	Z_FLF_PARAM_LONG(1, error_type);
	Z_FLF_PARAM_STR(2, error_msg, error_msg_tmp);

	if (!error_type || (error_type & ~E_FATAL_ERRORS)) {
		zend_argument_value_error(1, "must a fatal error type");
		goto flf_clean;
	}

	zend_error_unwind(error_type, "%s", ZSTR_VAL(error_msg));

flf_clean:
	Z_FLF_PARAM_FREE_STR(2, error_msg_tmp);
}
