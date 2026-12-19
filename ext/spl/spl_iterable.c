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

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "zend_exceptions.h"
#include "zend_generators.h"
#include "zend_interfaces.h"

typedef struct spl_iterable_source {
	zval iterable;
	zend_object_iterator *iter;
	/* Set if iterable is a Generator: it is read without going through iter. */
	zend_generator *generator;
	uint32_t pos;
	bool started;
	bool finished;
} spl_iterable_source;

typedef struct spl_iterable_callback {
	zend_fcall_info_cache fcc;
	uint32_t argc;
} spl_iterable_callback;

static void spl_iterable_source_init(spl_iterable_source *source, zval *iterable)
{
	memset(source, 0, sizeof(*source));
	ZVAL_COPY(&source->iterable, iterable);
}

static void spl_iterable_source_dtor(spl_iterable_source *source)
{
	if (source->iter) {
		zend_iterator_dtor(source->iter);
	}
	zval_ptr_dtor(&source->iterable);
}

static void spl_iterable_source_get_gc(spl_iterable_source *source, zend_get_gc_buffer *gc_buffer)
{
	zend_get_gc_buffer_add_zval(gc_buffer, &source->iterable);
	if (source->iter) {
		zend_get_gc_buffer_add_obj(gc_buffer, &source->iter->std);
	}
}

static bool spl_iterable_array_next(spl_iterable_source *source, zval *value, zval *key)
{
	const HashTable *ht = Z_ARRVAL(source->iterable);

	if (HT_IS_PACKED(ht)) {
		while (source->pos < ht->nNumUsed) {
			uint32_t pos = source->pos++;
			zval *entry = &ht->arPacked[pos];
			if (UNEXPECTED(Z_ISUNDEF_P(entry))) {
				continue;
			}
			if (value) {
				ZVAL_COPY_DEREF(value, entry);
			}
			if (key) {
				ZVAL_LONG(key, pos);
			}
			return true;
		}
	} else {
		while (source->pos < ht->nNumUsed) {
			Bucket *bucket = &ht->arData[source->pos++];
			if (UNEXPECTED(Z_ISUNDEF(bucket->val))) {
				continue;
			}
			if (value) {
				ZVAL_COPY_DEREF(value, &bucket->val);
			}
			if (key) {
				if (bucket->key) {
					ZVAL_STR_COPY(key, bucket->key);
				} else {
					ZVAL_LONG(key, bucket->h);
				}
			}
			return true;
		}
	}

	return false;
}

static bool spl_iterable_generator_current(zend_generator *generator, zval *value, zval *key)
{
	zend_generator *root = zend_generator_get_current(generator);

	if (!generator->execute_data || UNEXPECTED(EG(exception))) {
		return false;
	}
	if (value) {
		ZVAL_COPY_DEREF(value, &root->value);
	}
	if (key) {
		if (EXPECTED(!Z_ISUNDEF(root->key))) {
			ZVAL_COPY_DEREF(key, &root->key);
		} else {
			ZVAL_NULL(key);
		}
	}
	return true;
}

static bool spl_iterable_iterator_current(zend_object_iterator *iter, zval *value, zval *key)
{
	if (iter->funcs->valid(iter) == FAILURE || UNEXPECTED(EG(exception))) {
		return false;
	}
	if (value) {
		zval *data = iter->funcs->get_current_data(iter);
		if (UNEXPECTED(EG(exception)) || UNEXPECTED(!data)) {
			return false;
		}
		/* Fetching the key may free the current value. */
		ZVAL_COPY_DEREF(value, data);
	}
	if (key) {
		if (iter->funcs->get_current_key) {
			ZVAL_UNDEF(key);
			iter->funcs->get_current_key(iter, key);
			if (UNEXPECTED(EG(exception))) {
				zval_ptr_dtor(key);
				ZVAL_UNDEF(key);
				if (value) {
					zval_ptr_dtor(value);
					ZVAL_UNDEF(value);
				}
				return false;
			}
			if (UNEXPECTED(Z_ISREF_P(key))) {
				zend_unwrap_reference(key);
			}
		} else {
			ZVAL_LONG(key, iter->index);
		}
	}
	return true;
}

static bool spl_iterable_traversable_next(spl_iterable_source *source, zval *value, zval *key)
{
	if (UNEXPECTED(!source->started)) {
		zend_class_entry *ce = Z_OBJCE(source->iterable);

		source->started = true;
		source->iter = ce->get_iterator(ce, &source->iterable, 0);
		if (UNEXPECTED(EG(exception)) || UNEXPECTED(!source->iter)) {
			return false;
		}
		source->iter->index = 0;
		if (source->iter->funcs->rewind) {
			source->iter->funcs->rewind(source->iter);
		}
		if (ce == zend_ce_generator) {
			source->generator = (zend_generator *) Z_OBJ(source->iterable);
		}
	} else if (source->generator) {
		zend_generator_resume(source->generator);
	} else {
		source->iter->index++;
		source->iter->funcs->move_forward(source->iter);
	}
	if (UNEXPECTED(EG(exception))) {
		return false;
	}

	return source->generator
		? spl_iterable_generator_current(source->generator, value, key)
		: spl_iterable_iterator_current(source->iter, value, key);
}

/* Moves to the next entry and copies it. Pass NULL for what is not needed: it
 * is not fetched. Returns false at the end and if an exception was thrown. */
static bool spl_iterable_source_next(spl_iterable_source *source, zval *value, zval *key)
{
	if (UNEXPECTED(source->finished)) {
		return false;
	}

	/* An infinite source may be implemented in C as well. */
	if (UNEXPECTED(atomic_load_explicit(&EG(vm_interrupt), memory_order_relaxed))) {
		zend_fcall_interrupt(EG(current_execute_data));
		if (EG(exception)) {
			source->finished = true;
			return false;
		}
	}

	bool result = Z_TYPE(source->iterable) == IS_ARRAY
		? spl_iterable_array_next(source, value, key)
		: spl_iterable_traversable_next(source, value, key);
	source->finished = !result;
	return result;
}

static bool spl_iterable_is_func_args_name(const zend_string *name)
{
	static const char *const names[] = {"func_get_args", "func_get_arg", "func_num_args"};

	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		size_t len = strlen(names[i]);
		if (ZSTR_LEN(name) >= len
		 && zend_binary_strcasecmp(ZSTR_VAL(name) + ZSTR_LEN(name) - len, len, names[i], len) == 0
		 && (ZSTR_LEN(name) == len || ZSTR_VAL(name)[ZSTR_LEN(name) - len - 1] == '\\')) {
			return true;
		}
	}
	return false;
}

/* Passing an argument that is not declared is comparatively expensive. The key
 * is left out for user functions that cannot read it: they do not declare the
 * parameter and do not use func_get_args(), func_get_arg() or func_num_args(),
 * which cannot be called dynamically. */
static uint32_t spl_iterable_callback_argc(const zend_fcall_info_cache *fcc, uint32_t argc)
{
	const zend_function *func = fcc->function_handler;

	if (func->type != ZEND_USER_FUNCTION
	 || func->common.num_args >= argc
	 || (func->common.fn_flags & (ZEND_ACC_VARIADIC | ZEND_ACC_CALL_VIA_TRAMPOLINE))) {
		return argc;
	}

	const zend_op_array *op_array = &func->op_array;
	const zend_op *end = op_array->opcodes + op_array->last;
	for (const zend_op *opline = op_array->opcodes; opline < end; opline++) {
		switch (opline->opcode) {
			case ZEND_FUNC_GET_ARGS:
			case ZEND_FUNC_NUM_ARGS:
				return argc;
			case ZEND_INIT_FCALL:
			case ZEND_INIT_FCALL_BY_NAME:
			case ZEND_INIT_NS_FCALL_BY_NAME: {
				const zval *name = RT_CONSTANT(opline, opline->op2);
				if (Z_TYPE_P(name) != IS_STRING || spl_iterable_is_func_args_name(Z_STR_P(name))) {
					return argc;
				}
				break;
			}
		}
	}
	return argc - 1;
}

static void spl_iterable_callback_init(spl_iterable_callback *callback, const zend_fcall_info_cache *fcc, uint32_t argc)
{
	zend_fcc_dup(&callback->fcc, fcc);
	callback->argc = spl_iterable_callback_argc(fcc, argc);
}

/* Returns false if an exception was thrown. */
static bool spl_iterable_callback_call(spl_iterable_callback *callback, zval *retval, zval *args, uint32_t consumed_args)
{
	zend_fcall_info_cache *fcc = &callback->fcc;

	if (UNEXPECTED(fcc->function_handler->common.fn_flags & ZEND_ACC_CALL_VIA_TRAMPOLINE)) {
		/* zend_call_function() clears the function_handler of a trampoline. */
		zend_call_known_fcc(fcc, retval, callback->argc, args, NULL);
	} else {
		zend_fcall_info fci = {
			.size = sizeof(fci),
			.retval = retval,
			.params = args,
			.param_count = callback->argc,
			.consumed_args = consumed_args,
		};
		zend_call_function(&fci, fcc);
	}

	if (UNEXPECTED(Z_ISUNDEF_P(retval))) {
		return false;
	}
	if (UNEXPECTED(EG(exception))) {
		zval_ptr_dtor(retval);
		return false;
	}
	if (UNEXPECTED(Z_ISREF_P(retval))) {
		zend_unwrap_reference(retval);
	}
	return true;
}

static bool spl_iterable_callback_matches(spl_iterable_callback *callback, zval *value, zval *key)
{
	zval args[2], retval;

	ZVAL_COPY_VALUE(&args[0], value);
	ZVAL_COPY_VALUE(&args[1], key);
	if (!spl_iterable_callback_call(callback, &retval, args, 0)) {
		return false;
	}
	bool result = zend_is_true(&retval);
	zval_ptr_dtor(&retval);
	return result;
}

/* map() and filter() */

typedef struct spl_iterable_callback_state {
	spl_iterable_source source;
	spl_iterable_callback callback;
} spl_iterable_callback_state;

static void spl_iterable_callback_state_free(void *data)
{
	spl_iterable_callback_state *state = data;

	spl_iterable_source_dtor(&state->source);
	zend_fcc_dtor(&state->callback.fcc);
	efree(state);
}

static void spl_iterable_callback_state_get_gc(void *data, zend_get_gc_buffer *gc_buffer)
{
	spl_iterable_callback_state *state = data;

	spl_iterable_source_get_gc(&state->source, gc_buffer);
	zend_get_gc_buffer_add_fcc(gc_buffer, &state->callback.fcc);
}

static bool spl_iterable_map_resume(zend_generator *generator, void *data)
{
	spl_iterable_callback_state *state = data;
	zval args[2];

	if (!spl_iterable_source_next(&state->source, &args[0], &args[1])) {
		return false;
	}
	bool result = spl_iterable_callback_call(&state->callback, &generator->value, args, 0);
	zval_ptr_dtor(&args[0]);
	if (UNEXPECTED(!result)) {
		ZVAL_UNDEF(&generator->value);
		zval_ptr_dtor(&args[1]);
		return false;
	}
	ZVAL_COPY_VALUE(&generator->key, &args[1]);
	return true;
}

static bool spl_iterable_filter_resume(zend_generator *generator, void *data)
{
	spl_iterable_callback_state *state = data;
	zval value, key;

	while (spl_iterable_source_next(&state->source, &value, &key)) {
		if (spl_iterable_callback_matches(&state->callback, &value, &key)) {
			ZVAL_COPY_VALUE(&generator->value, &value);
			ZVAL_COPY_VALUE(&generator->key, &key);
			return true;
		}
		zval_ptr_dtor(&value);
		zval_ptr_dtor(&key);
		if (UNEXPECTED(EG(exception))) {
			return false;
		}
	}
	return false;
}

static const zend_native_generator_funcs spl_iterable_map_funcs = {
	.resume = spl_iterable_map_resume,
	.free = spl_iterable_callback_state_free,
	.get_gc = spl_iterable_callback_state_get_gc,
};

static const zend_native_generator_funcs spl_iterable_filter_funcs = {
	.resume = spl_iterable_filter_resume,
	.free = spl_iterable_callback_state_free,
	.get_gc = spl_iterable_callback_state_get_gc,
};

static void spl_iterable_create_with_callback(INTERNAL_FUNCTION_PARAMETERS, const zend_native_generator_funcs *funcs)
{
	zval *iterable;
	zend_fcall_info fci;
	zend_fcall_info_cache fcc;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_ITERABLE(iterable)
		Z_PARAM_FUNC_NO_TRAMPOLINE_FREE(fci, fcc)
	ZEND_PARSE_PARAMETERS_END();

	spl_iterable_callback_state *state = emalloc(sizeof(*state));
	spl_iterable_source_init(&state->source, iterable);
	spl_iterable_callback_init(&state->callback, &fcc, 2);

	zend_generator_init_native(return_value, execute_data, funcs, state);
}

PHP_FUNCTION(iterable_map)
{
	spl_iterable_create_with_callback(INTERNAL_FUNCTION_PARAM_PASSTHRU, &spl_iterable_map_funcs);
}

PHP_FUNCTION(iterable_filter)
{
	spl_iterable_create_with_callback(INTERNAL_FUNCTION_PARAM_PASSTHRU, &spl_iterable_filter_funcs);
}

/* take(), skip() and chunk() */

typedef struct spl_iterable_count_state {
	spl_iterable_source source;
	zend_long count;
} spl_iterable_count_state;

static void spl_iterable_count_state_free(void *data)
{
	spl_iterable_count_state *state = data;

	spl_iterable_source_dtor(&state->source);
	efree(state);
}

static void spl_iterable_count_state_get_gc(void *data, zend_get_gc_buffer *gc_buffer)
{
	spl_iterable_count_state *state = data;

	spl_iterable_source_get_gc(&state->source, gc_buffer);
}

static bool spl_iterable_take_resume(zend_generator *generator, void *data)
{
	spl_iterable_count_state *state = data;

	/* The source is not advanced past the last entry. */
	if (state->count == 0) {
		return false;
	}
	state->count--;
	return spl_iterable_source_next(&state->source, &generator->value, &generator->key);
}

static bool spl_iterable_skip_resume(zend_generator *generator, void *data)
{
	spl_iterable_count_state *state = data;

	for (; state->count > 0; state->count--) {
		if (!spl_iterable_source_next(&state->source, NULL, NULL)) {
			return false;
		}
	}
	return spl_iterable_source_next(&state->source, &generator->value, &generator->key);
}

static bool spl_iterable_chunk_resume(zend_generator *generator, void *data)
{
	spl_iterable_count_state *state = data;
	zval value, list;

	if (!spl_iterable_source_next(&state->source, &value, NULL)) {
		return false;
	}
	array_init(&list);
	zend_hash_next_index_insert_new(Z_ARRVAL(list), &value);
	for (zend_long i = 1; i < state->count; i++) {
		if (!spl_iterable_source_next(&state->source, &value, NULL)) {
			break;
		}
		zend_hash_next_index_insert_new(Z_ARRVAL(list), &value);
	}
	if (UNEXPECTED(EG(exception))) {
		zval_ptr_dtor(&list);
		return false;
	}
	ZVAL_COPY_VALUE(&generator->value, &list);
	return true;
}

static const zend_native_generator_funcs spl_iterable_take_funcs = {
	.resume = spl_iterable_take_resume,
	.free = spl_iterable_count_state_free,
	.get_gc = spl_iterable_count_state_get_gc,
};

static const zend_native_generator_funcs spl_iterable_skip_funcs = {
	.resume = spl_iterable_skip_resume,
	.free = spl_iterable_count_state_free,
	.get_gc = spl_iterable_count_state_get_gc,
};

static const zend_native_generator_funcs spl_iterable_chunk_funcs = {
	.resume = spl_iterable_chunk_resume,
	.free = spl_iterable_count_state_free,
	.get_gc = spl_iterable_count_state_get_gc,
};

static void spl_iterable_create_with_count(INTERNAL_FUNCTION_PARAMETERS, const zend_native_generator_funcs *funcs, zend_long min)
{
	zval *iterable;
	zend_long count;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_ITERABLE(iterable)
		Z_PARAM_LONG(count)
	ZEND_PARSE_PARAMETERS_END();

	if (count < min) {
		zend_argument_value_error(2, min == 0 ? "must be greater than or equal to 0" : "must be greater than 0");
		RETURN_THROWS();
	}

	spl_iterable_count_state *state = emalloc(sizeof(*state));
	spl_iterable_source_init(&state->source, iterable);
	state->count = count;

	zend_generator_init_native(return_value, execute_data, funcs, state);
}

PHP_FUNCTION(iterable_take)
{
	spl_iterable_create_with_count(INTERNAL_FUNCTION_PARAM_PASSTHRU, &spl_iterable_take_funcs, 0);
}

PHP_FUNCTION(iterable_skip)
{
	spl_iterable_create_with_count(INTERNAL_FUNCTION_PARAM_PASSTHRU, &spl_iterable_skip_funcs, 0);
}

PHP_FUNCTION(iterable_chunk)
{
	spl_iterable_create_with_count(INTERNAL_FUNCTION_PARAM_PASSTHRU, &spl_iterable_chunk_funcs, 1);
}

/* concat() and zip() */

typedef struct spl_iterable_sources_state {
	uint32_t pos;
	uint32_t num_sources;
	spl_iterable_source sources[] ZEND_ELEMENT_COUNT(num_sources);
} spl_iterable_sources_state;

static void spl_iterable_sources_state_free(void *data)
{
	spl_iterable_sources_state *state = data;

	for (uint32_t i = 0; i < state->num_sources; i++) {
		spl_iterable_source_dtor(&state->sources[i]);
	}
	efree(state);
}

static void spl_iterable_sources_state_get_gc(void *data, zend_get_gc_buffer *gc_buffer)
{
	spl_iterable_sources_state *state = data;

	for (uint32_t i = 0; i < state->num_sources; i++) {
		spl_iterable_source_get_gc(&state->sources[i], gc_buffer);
	}
}

static bool spl_iterable_concat_resume(zend_generator *generator, void *data)
{
	spl_iterable_sources_state *state = data;

	while (state->pos < state->num_sources) {
		if (spl_iterable_source_next(&state->sources[state->pos], &generator->value, &generator->key)) {
			return true;
		}
		if (UNEXPECTED(EG(exception))) {
			return false;
		}
		state->pos++;
	}
	return false;
}

static bool spl_iterable_zip_resume(zend_generator *generator, void *data)
{
	spl_iterable_sources_state *state = data;
	zval value, list;

	if (state->num_sources == 0) {
		return false;
	}
	array_init_size(&list, state->num_sources);
	for (uint32_t i = 0; i < state->num_sources; i++) {
		if (!spl_iterable_source_next(&state->sources[i], &value, NULL)) {
			zval_ptr_dtor(&list);
			return false;
		}
		zend_hash_next_index_insert_new(Z_ARRVAL(list), &value);
	}
	ZVAL_COPY_VALUE(&generator->value, &list);
	return true;
}

static const zend_native_generator_funcs spl_iterable_concat_funcs = {
	.resume = spl_iterable_concat_resume,
	.free = spl_iterable_sources_state_free,
	.get_gc = spl_iterable_sources_state_get_gc,
};

static const zend_native_generator_funcs spl_iterable_zip_funcs = {
	.resume = spl_iterable_zip_resume,
	.free = spl_iterable_sources_state_free,
	.get_gc = spl_iterable_sources_state_get_gc,
};

static void spl_iterable_create_with_sources(INTERNAL_FUNCTION_PARAMETERS, const zend_native_generator_funcs *funcs)
{
	zval *args;
	uint32_t argc;

	ZEND_PARSE_PARAMETERS_START(0, -1)
		Z_PARAM_VARIADIC('*', args, argc)
	ZEND_PARSE_PARAMETERS_END();

	for (uint32_t i = 0; i < argc; i++) {
		if (UNEXPECTED(!zend_is_iterable(&args[i]))) {
			zend_argument_type_error(i + 1, "must be of type Traversable|array, %s given", zend_zval_value_name(&args[i]));
			RETURN_THROWS();
		}
	}

	spl_iterable_sources_state *state = emalloc(
		zend_safe_address_guarded(argc, sizeof(spl_iterable_source), sizeof(*state)));
	state->pos = 0;
	state->num_sources = argc;
	for (uint32_t i = 0; i < argc; i++) {
		spl_iterable_source_init(&state->sources[i], &args[i]);
	}

	zend_generator_init_native(return_value, execute_data, funcs, state);
}

PHP_FUNCTION(iterable_concat)
{
	spl_iterable_create_with_sources(INTERNAL_FUNCTION_PARAM_PASSTHRU, &spl_iterable_concat_funcs);
}

PHP_FUNCTION(iterable_zip)
{
	spl_iterable_create_with_sources(INTERNAL_FUNCTION_PARAM_PASSTHRU, &spl_iterable_zip_funcs);
}

/* range() */

typedef struct spl_iterable_range_state {
	zend_long current;
	zend_long end;
	zend_long step;
	bool finished;
} spl_iterable_range_state;

static bool spl_iterable_range_resume(zend_generator *generator, void *data)
{
	spl_iterable_range_state *state = data;

	if (state->finished) {
		return false;
	}
	ZVAL_LONG(&generator->value, state->current);

	zend_ulong current = state->current, end = state->end, step = state->step;
	if (state->step > 0 ? end - current < step : current - end < 0 - step) {
		state->finished = true;
	} else {
		state->current = (zend_long) (current + step);
	}
	return true;
}

static void spl_iterable_range_free(void *data)
{
	efree(data);
}

static const zend_native_generator_funcs spl_iterable_range_funcs = {
	.resume = spl_iterable_range_resume,
	.free = spl_iterable_range_free,
};

PHP_FUNCTION(iterable_range)
{
	zend_long start = 0, end = 0, step = 1;
	bool end_is_null = true;

	ZEND_PARSE_PARAMETERS_START(0, 3)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(start)
		Z_PARAM_LONG_OR_NULL(end, end_is_null)
		Z_PARAM_LONG(step)
	ZEND_PARSE_PARAMETERS_END();

	if (step == 0) {
		zend_argument_value_error(3, "cannot be 0");
		RETURN_THROWS();
	}
	if (end_is_null) {
		end = step > 0 ? ZEND_LONG_MAX : ZEND_LONG_MIN;
	}

	spl_iterable_range_state *state = emalloc(sizeof(*state));
	state->current = start;
	state->end = end;
	state->step = step;
	state->finished = step > 0 ? start > end : start < end;

	zend_generator_init_native(return_value, execute_data, &spl_iterable_range_funcs, state);
}

PHP_FUNCTION(iterable_reduce)
{
	zval *iterable, *initial = NULL;
	zend_fcall_info fci;
	zend_fcall_info_cache fcc;
	spl_iterable_source source;
	spl_iterable_callback callback;
	zval args[3];

	ZEND_PARSE_PARAMETERS_START(2, 3)
		Z_PARAM_ITERABLE(iterable)
		Z_PARAM_FUNC_NO_TRAMPOLINE_FREE(fci, fcc)
		Z_PARAM_OPTIONAL
		Z_PARAM_ZVAL(initial)
	ZEND_PARSE_PARAMETERS_END();

	if (initial) {
		ZVAL_COPY(return_value, initial);
	}
	spl_iterable_source_init(&source, iterable);
	spl_iterable_callback_init(&callback, &fcc, 3);

	while (spl_iterable_source_next(&source, &args[1], &args[2])) {
		/* The carry is moved, so that the callback can modify it in place. */
		ZVAL_COPY_VALUE(&args[0], return_value);
		bool result = spl_iterable_callback_call(&callback, return_value, args, zend_fci_consumed_arg(0));
		zval_ptr_dtor(&args[0]);
		zval_ptr_dtor(&args[1]);
		zval_ptr_dtor(&args[2]);
		if (UNEXPECTED(!result)) {
			ZVAL_NULL(return_value);
			break;
		}
		if (UNEXPECTED(EG(exception))) {
			break;
		}
	}

	zend_fcc_dtor(&callback.fcc);
	spl_iterable_source_dtor(&source);
}

static void spl_iterable_any_all(INTERNAL_FUNCTION_PARAMETERS, bool stop_on)
{
	zval *iterable, value, key;
	zend_fcall_info fci;
	zend_fcall_info_cache fcc;
	spl_iterable_source source;
	spl_iterable_callback callback;
	bool result = !stop_on;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_ITERABLE(iterable)
		Z_PARAM_FUNC_NO_TRAMPOLINE_FREE(fci, fcc)
	ZEND_PARSE_PARAMETERS_END();

	spl_iterable_source_init(&source, iterable);
	spl_iterable_callback_init(&callback, &fcc, 2);

	while (result != stop_on && spl_iterable_source_next(&source, &value, &key)) {
		result = spl_iterable_callback_matches(&callback, &value, &key);
		zval_ptr_dtor(&value);
		zval_ptr_dtor(&key);
		if (UNEXPECTED(EG(exception))) {
			break;
		}
	}

	zend_fcc_dtor(&callback.fcc);
	spl_iterable_source_dtor(&source);
	RETURN_BOOL(result);
}

PHP_FUNCTION(iterable_any)
{
	spl_iterable_any_all(INTERNAL_FUNCTION_PARAM_PASSTHRU, true);
}

PHP_FUNCTION(iterable_all)
{
	spl_iterable_any_all(INTERNAL_FUNCTION_PARAM_PASSTHRU, false);
}

PHP_FUNCTION(iterable_first)
{
	zval *iterable;
	spl_iterable_source source;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_ITERABLE(iterable)
	ZEND_PARSE_PARAMETERS_END();

	spl_iterable_source_init(&source, iterable);
	spl_iterable_source_next(&source, return_value, NULL);
	spl_iterable_source_dtor(&source);
}

PHP_FUNCTION(iterable_first_key)
{
	zval *iterable;
	spl_iterable_source source;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_ITERABLE(iterable)
	ZEND_PARSE_PARAMETERS_END();

	spl_iterable_source_init(&source, iterable);
	spl_iterable_source_next(&source, NULL, return_value);
	spl_iterable_source_dtor(&source);
}

PHP_FUNCTION(iterable_count)
{
	zval *iterable;
	spl_iterable_source source;
	zend_long count = 0;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_ITERABLE(iterable)
	ZEND_PARSE_PARAMETERS_END();

	if (Z_TYPE_P(iterable) == IS_ARRAY) {
		RETURN_LONG(zend_hash_num_elements(Z_ARRVAL_P(iterable)));
	}

	spl_iterable_source_init(&source, iterable);
	while (spl_iterable_source_next(&source, NULL, NULL)) {
		count++;
	}
	spl_iterable_source_dtor(&source);
	RETURN_LONG(count);
}

PHP_FUNCTION(iterable_collect)
{
	zval *iterable, value, key;
	bool preserve_keys = false;
	spl_iterable_source source;

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_ITERABLE(iterable)
		Z_PARAM_OPTIONAL
		Z_PARAM_BOOL(preserve_keys)
	ZEND_PARSE_PARAMETERS_END();

	if (Z_TYPE_P(iterable) == IS_ARRAY) {
		if (preserve_keys) {
			RETURN_COPY(iterable);
		}
		RETURN_ARR(zend_array_to_list(Z_ARRVAL_P(iterable)));
	}

	array_init(return_value);
	spl_iterable_source_init(&source, iterable);
	if (preserve_keys) {
		while (spl_iterable_source_next(&source, &value, &key)) {
			array_set_zval_key(Z_ARRVAL_P(return_value), &key, &value);
			zval_ptr_dtor(&value);
			zval_ptr_dtor(&key);
			if (UNEXPECTED(EG(exception))) {
				break;
			}
		}
	} else {
		while (spl_iterable_source_next(&source, &value, NULL)) {
			if (UNEXPECTED(!zend_hash_next_index_insert_new(Z_ARRVAL_P(return_value), &value))) {
				zval_ptr_dtor(&value);
				zend_cannot_add_element();
				break;
			}
		}
	}
	spl_iterable_source_dtor(&source);
}
