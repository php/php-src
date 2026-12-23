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
*/

/* Included from zend_jit.c after zend_jit_ir.c. */

#define ZEND_JIT_CB_MAP    1
#define ZEND_JIT_CB_FILTER 2
#define ZEND_JIT_CB_USORT  3

#define ZEND_JIT_CB_BODY_NONE 0
#define ZEND_JIT_CB_BODY_ID   1
#define ZEND_JIT_CB_BODY_OP   2

typedef struct _zend_jit_cb_body {
	uint8_t kind;
	uint8_t opcode;
	int8_t op1;
	int8_t op2;
	zend_long c1;
	zend_long c2;
} zend_jit_cb_body;

typedef struct _zend_jit_cb_target {
	zend_function *func;
	zend_object *obj;
	zend_class_entry *scope;
	const zend_op_array *user;
	bool closure;
} zend_jit_cb_target;

typedef struct _zend_jit_usort_buf {
	uint32_t n;
	HashTable *out;
	zval *a;
	zval *b;
} zend_jit_usort_buf;

static uint8_t zend_jit_cmp_dep_thrown;

static void ZEND_FASTCALL zend_jit_cmp_dep_reset(void)
{
	zend_jit_cmp_dep_thrown = 0;
}

static zend_long zend_jit_cb_get_long(zval *zv)
{
	if (Z_ISUNDEF_P(zv)) {
		return 0;
	}
	if (EXPECTED(Z_TYPE_P(zv) == IS_LONG)) {
		return Z_LVAL_P(zv);
	}
	zend_long ret = zval_get_long_func(zv, false);
	zval_ptr_dtor(zv);
	return ret;
}

static int ZEND_FASTCALL zend_jit_cb_invoke(zend_function     *fn,
                                            zend_object       *obj,
                                            zend_class_entry  *scope,
                                            zval              *arg,
                                            zval              *retval)
{
	ZVAL_UNDEF(retval);
	zend_call_known_function(fn, obj, scope, retval, 1, arg, NULL);
	if (UNEXPECTED(EG(exception)) || UNEXPECTED(Z_ISUNDEF_P(retval))) {
		zval_ptr_dtor(retval);
		ZVAL_UNDEF(retval);
		return 0;
	}
	return 1;
}

static int ZEND_FASTCALL zend_jit_cb_invoke_closure(zend_object  *closure_obj,
                                                    zval         *arg,
                                                    zval         *retval)
{
	zend_closure *closure = (zend_closure *) closure_obj;
	return zend_jit_cb_invoke(&closure->func, closure->this_ptr, closure->called_scope, arg, retval);
}

static int ZEND_FASTCALL zend_jit_cb_cmp(zend_function     *fn,
                                         zend_object       *obj,
                                         zend_class_entry  *scope,
                                         zval              *a,
                                         zval              *b)
{
	zval args[2], retval;
	zend_long ret;

	if (UNEXPECTED(EG(exception))) {
		return 0;
	}
	ZVAL_COPY_VALUE(&args[0], a);
	ZVAL_COPY_VALUE(&args[1], b);
	ZVAL_UNDEF(&retval);
	zend_call_known_function(fn, obj, scope, &retval, 2, args, NULL);
	if (UNEXPECTED(EG(exception)) || UNEXPECTED(Z_ISUNDEF(retval))) {
		zval_ptr_dtor(&retval);
		return 0;
	}
	if (Z_TYPE(retval) == IS_FALSE || Z_TYPE(retval) == IS_TRUE) {
		if (!zend_jit_cmp_dep_thrown) {
			php_error_docref(NULL, E_DEPRECATED,
				"Returning bool from comparison function is deprecated, "
				"return an integer less than, equal to, or greater than zero");
			zend_jit_cmp_dep_thrown = 1;
		}
		if (Z_TYPE(retval) == IS_FALSE) {
			ZVAL_UNDEF(&retval);
			ZVAL_COPY_VALUE(&args[0], b);
			ZVAL_COPY_VALUE(&args[1], a);
			zend_call_known_function(fn, obj, scope, &retval, 2, args, NULL);
			if (UNEXPECTED(EG(exception)) || UNEXPECTED(Z_ISUNDEF(retval))) {
				zval_ptr_dtor(&retval);
				return 0;
			}
			ret = zend_jit_cb_get_long(&retval);
			return -ZEND_NORMALIZE_BOOL(ret);
		}
	}
	ret = zend_jit_cb_get_long(&retval);
	return ZEND_NORMALIZE_BOOL(ret);
}

static int ZEND_FASTCALL zend_jit_cb_cmp_closure(zend_object *closure_obj, zval *a, zval *b)
{
	zend_closure *closure = (zend_closure *) closure_obj;
	return zend_jit_cb_cmp(&closure->func, closure->this_ptr, closure->called_scope, a, b);
}

static HashTable *ZEND_FASTCALL zend_jit_ht_pin(zval *zv)
{
	HashTable *ht = Z_ARRVAL_P(zv);
	if (!(GC_FLAGS(ht) & GC_IMMUTABLE)) {
		GC_ADDREF(ht);
	}
	return ht;
}

static void ZEND_FASTCALL zend_jit_ht_unpin(HashTable *ht)
{
	if (!ht || (GC_FLAGS(ht) & GC_IMMUTABLE)) {
		return;
	}
	if (GC_DELREF(ht) == 0) {
		zend_array_destroy(ht);
	} else {
		gc_check_possible_root((zend_refcounted *) ht);
	}
}

static HashTable *ZEND_FASTCALL zend_jit_new_packed_size(uint32_t n)
{
	HashTable *ht = zend_new_array(n);
	zend_hash_real_init_packed(ht);
	gc_possible_root((zend_refcounted *) ht);
	return ht;
}

static HashTable *ZEND_FASTCALL zend_jit_new_ht(uint32_t n)
{
	HashTable *ht = zend_new_array(n);
	gc_possible_root((zend_refcounted *) ht);
	return ht;
}

static zval *ZEND_FASTCALL zend_jit_zval_alloc(void)
{
	zval *z = emalloc(sizeof(zval));
	ZVAL_UNDEF(z);
	return z;
}

static void ZEND_FASTCALL zend_jit_zval_efree(zval *z)
{
	efree(z);
}

static void ZEND_FASTCALL zend_jit_zval_dtor_undef(zval *z)
{
	zval_ptr_dtor(z);
	ZVAL_UNDEF(z);
}

static void ZEND_FASTCALL zend_jit_store_ht(zval *dst, HashTable *ht, uint32_t is_cv)
{
	if (is_cv) {
		zval_ptr_dtor(dst);
	}
	ZVAL_ARR(dst, ht);
}

static void ZEND_FASTCALL zend_jit_store_true(zval *dst, uint32_t is_cv)
{
	if (is_cv) {
		zval_ptr_dtor(dst);
	}
	ZVAL_TRUE(dst);
}

static void ZEND_FASTCALL zend_jit_copy_result(zval *dst, zval *src, uint32_t is_cv)
{
	if (dst == src) {
		return;
	}
	if (is_cv) {
		zval_ptr_dtor(dst);
	}
	ZVAL_COPY(dst, src);
}

static void ZEND_FASTCALL zend_jit_throw_not_array(const zval *zv, uint32_t arg_num)
{
	zend_wrong_parameter_type_error(arg_num, Z_EXPECTED_ARRAY, zv);
}

static void ZEND_FASTCALL zend_jit_throw_bad_cb(uint32_t arg_num)
{
	zend_argument_type_error(arg_num, "must be a valid callback");
}

/* IS_UNDEF and bools leave the value word unset. ZVAL_COPY_VALUE still loads it. */
static zend_always_inline void zend_jit_zval_clear_value(zval *z)
{
	Z_COUNTED_P(z) = NULL;
}

static void ZEND_FASTCALL zend_jit_packed_append(HashTable *ht, zval *val)
{
	if (ht->nNumUsed >= ht->nTableSize) {
		zend_hash_packed_grow(ht);
	}
	ZVAL_COPY_VALUE(&ht->arPacked[ht->nNumUsed], val);
	if (Z_TYPE_P(val) != IS_UNDEF) {
		ht->nNumOfElements++;
	}
	ht->nNumUsed++;
	ht->nNextFreeElement = ht->nNumUsed;
	ht->nInternalPointer = 0;
	ZVAL_UNDEF(val);
}

static void ZEND_FASTCALL zend_jit_packed_append_undef(HashTable *ht)
{
	zval undef;
	ZVAL_UNDEF(&undef);
	zend_jit_zval_clear_value(&undef);
	zend_jit_packed_append(ht, &undef);
}

static void ZEND_FASTCALL zend_jit_packed_append_long(HashTable *ht, zend_long v)
{
	zval z;
	ZVAL_LONG(&z, v);
	zend_jit_packed_append(ht, &z);
}

static void ZEND_FASTCALL zend_jit_packed_append_double(HashTable *ht, double v)
{
	zval z;
	ZVAL_DOUBLE(&z, v);
	zend_jit_packed_append(ht, &z);
}

static void ZEND_FASTCALL zend_jit_packed_append_bool(HashTable *ht, uint32_t v)
{
	zval z;
	ZVAL_BOOL(&z, v);
	zend_jit_zval_clear_value(&z);
	zend_jit_packed_append(ht, &z);
}

static void ZEND_FASTCALL zend_jit_packed_append_copy(HashTable *ht, zval *el)
{
	zval tmp;
	ZVAL_COPY(&tmp, el);
	zend_jit_packed_append(ht, &tmp);
}

static void ZEND_FASTCALL zend_jit_hash_insert(HashTable *ht, Bucket *b, zval *val)
{
	if (b->key) {
		zend_hash_add_new(ht, b->key, val);
	} else {
		zend_hash_index_add_new(ht, b->h, val);
	}
	ZVAL_UNDEF(val);
}

static void ZEND_FASTCALL zend_jit_hash_insert_long(HashTable *ht, Bucket *b, zend_long v)
{
	zval z;
	ZVAL_LONG(&z, v);
	zend_jit_hash_insert(ht, b, &z);
}

static void ZEND_FASTCALL zend_jit_hash_insert_double(HashTable *ht, Bucket *b, double v)
{
	zval z;
	ZVAL_DOUBLE(&z, v);
	zend_jit_hash_insert(ht, b, &z);
}

static void ZEND_FASTCALL zend_jit_hash_insert_bool(HashTable *ht, Bucket *b, uint32_t v)
{
	zval z;
	ZVAL_BOOL(&z, v);
	zend_jit_zval_clear_value(&z);
	zend_jit_hash_insert(ht, b, &z);
}

static void ZEND_FASTCALL zend_jit_hash_insert_copy(HashTable *ht, Bucket *b)
{
	zval tmp;
	ZVAL_COPY(&tmp, &b->val);
	zend_jit_hash_insert(ht, b, &tmp);
}

static uint32_t ZEND_FASTCALL zend_jit_is_true_consume(zval *zv)
{
	uint32_t keep;
	if (Z_TYPE_P(zv) == IS_TRUE) {
		keep = 1;
	} else if (Z_TYPE_P(zv) == IS_FALSE) {
		keep = 0;
	} else {
		keep = zend_is_true(zv) ? 1 : 0;
		zval_ptr_dtor(zv);
	}
	ZVAL_UNDEF(zv);
	return keep;
}

static uint32_t ZEND_FASTCALL zend_jit_zval_is_true(const zval *zv)
{
	return zend_is_true(zv) ? 1 : 0;
}

static void ZEND_FASTCALL zend_jit_destroy_ht(HashTable *ht)
{
	if (ht) {
		zend_array_destroy(ht);
	}
}

static void ZEND_FASTCALL zend_jit_filter_packed(HashTable  *out,
                                                 uint32_t    idx,
                                                 zval       *el,
                                                 uint32_t    keep)
{
	zval tmp;
	if (!keep) {
		return;
	}
	ZVAL_COPY(&tmp, el);
	zend_hash_index_add_new(out, idx, &tmp);
	ZVAL_UNDEF(&tmp);
}

static void ZEND_FASTCALL zend_jit_filter_bucket(HashTable *out, Bucket *b, uint32_t keep)
{
	zval tmp;
	if (!keep) {
		return;
	}
	ZVAL_COPY(&tmp, &b->val);
	if (b->key) {
		zend_hash_add_new(out, b->key, &tmp);
	} else {
		zend_hash_index_add_new(out, b->h, &tmp);
	}
	ZVAL_UNDEF(&tmp);
}

static void ZEND_FASTCALL zend_jit_zval_move(zval *dst, zval *src)
{
	ZVAL_COPY_VALUE(dst, src);
}

static zend_jit_usort_buf *ZEND_FASTCALL zend_jit_usort_prepare(zval *array)
{
	HashTable *src = Z_ARRVAL_P(array);
	uint32_t n = zend_hash_num_elements(src);
	HashTable *dup, *out;
	zend_jit_usort_buf *buf;
	zval *v;
	uint32_t i;

	if (n == 0) {
		return NULL;
	}
	dup = zend_array_dup(src);
	out = zend_new_array(n);
	zend_hash_real_init_packed(out);
	gc_possible_root((zend_refcounted *) out);
	i = 0;
	ZEND_HASH_FOREACH_VAL(dup, v) {
		ZVAL_COPY_VALUE(&out->arPacked[i], v);
		ZVAL_UNDEF(v);
		i++;
	} ZEND_HASH_FOREACH_END();
	out->nNumUsed = i;
	out->nNumOfElements = i;
	out->nNextFreeElement = i;
	out->nInternalPointer = 0;
	zend_array_destroy(dup);

	buf = emalloc(sizeof(zend_jit_usort_buf));
	buf->n = i;
	buf->out = out;
	buf->a = out->arPacked;
	buf->b = safe_emalloc(i, sizeof(zval), 0);
	return buf;
}

static void ZEND_FASTCALL zend_jit_usort_finish(zval *cv, zend_jit_usort_buf *buf, zval *sorted)
{
	HashTable *out = buf->out;
	uint32_t n = buf->n;
	zval garbage;

	if (sorted != buf->a) {
		memcpy(out->arPacked, sorted, sizeof(zval) * n);
	}
	efree(buf->b);
	efree(buf);
	out->nNumUsed = n;
	out->nNumOfElements = n;
	out->nNextFreeElement = n;
	out->nInternalPointer = 0;
	ZVAL_COPY_VALUE(&garbage, cv);
	ZVAL_ARR(cv, out);
	zval_ptr_dtor(&garbage);
}

static const zend_op *zend_jit_callback_span(const zend_op  *init,
                                             const zend_op  *limit,
                                             int            *kind,
                                             const zend_op **cb_send,
                                             const zend_op **arr_send)
{
	zval *name;
	int k;
	const zend_op *sends[2];
	int n = 0;
	const zend_op *op;

	if (!init || !limit || init > limit || init->opcode != ZEND_INIT_FCALL || init->extended_value != 2) {
		return NULL;
	}
	name = RT_CONSTANT(init, init->op2);
	if (Z_TYPE_P(name) != IS_STRING) {
		return NULL;
	}
	if (zend_string_equals_literal(Z_STR_P(name), "array_map")) {
		k = ZEND_JIT_CB_MAP;
	} else if (zend_string_equals_literal(Z_STR_P(name), "array_filter")) {
		k = ZEND_JIT_CB_FILTER;
	} else if (zend_string_equals_literal(Z_STR_P(name), "usort")) {
		k = ZEND_JIT_CB_USORT;
	} else {
		return NULL;
	}

	op = init + 1;
	while (op <= limit && n < 2) {
		switch (op->opcode) {
			case ZEND_NOP:
			case ZEND_EXT_STMT:
			case ZEND_EXT_FCALL_BEGIN:
			case ZEND_EXT_FCALL_END:
			case ZEND_TICKS:
				op++;
				break;
			case ZEND_SEND_VAL:
			case ZEND_SEND_VAR:
			case ZEND_SEND_REF:
				if (op->op2_type == IS_CONST) {
					return NULL;
				}
				sends[n++] = op;
				op++;
				break;
			default:
				return NULL;
		}
	}
	if (n != 2 || op > limit || op->opcode != ZEND_DO_ICALL) {
		return NULL;
	}
	if (k == ZEND_JIT_CB_MAP) {
		if (sends[0]->opcode == ZEND_SEND_REF || sends[1]->opcode == ZEND_SEND_REF) {
			return NULL;
		}
		*cb_send = sends[0];
		*arr_send = sends[1];
	} else if (k == ZEND_JIT_CB_FILTER) {
		if (sends[0]->opcode == ZEND_SEND_REF || sends[1]->opcode == ZEND_SEND_REF) {
			return NULL;
		}
		*arr_send = sends[0];
		*cb_send = sends[1];
	} else {
		if (sends[0]->op1_type != IS_CV || sends[0]->opcode == ZEND_SEND_VAL || sends[1]->opcode == ZEND_SEND_REF) {
			return NULL;
		}
		*arr_send = sends[0];
		*cb_send = sends[1];
	}
	*kind = k;
	return op;
}

static int zend_jit_trace_cover_callback(zend_jit_trace_rec **pp,
                                         const zend_op       *init,
                                         const zend_op       *do_op)
{
	zend_jit_trace_rec *q = *pp;
	const zend_op *expect = init;
	int guard = 0;

	while (expect < do_op) {
		if (++guard > 32) {
			return 0;
		}
		expect++;
		for (;;) {
			q++;
			if (q->op == ZEND_JIT_TRACE_VM) {
				if (q->opline != expect) {
					return 0;
				}
				break;
			}
			if (q->op == ZEND_JIT_TRACE_INIT_CALL
			 || q->op == ZEND_JIT_TRACE_DO_ICALL
			 || q->op == ZEND_JIT_TRACE_OP1_TYPE
			 || q->op == ZEND_JIT_TRACE_OP2_TYPE
			 || q->op == ZEND_JIT_TRACE_VAL_INFO) {
				continue;
			}
			return 0;
		}
	}
	for (;;) {
		uint8_t n = (q + 1)->op;
		if (n == ZEND_JIT_TRACE_OP1_TYPE || n == ZEND_JIT_TRACE_OP2_TYPE
		 || n == ZEND_JIT_TRACE_VAL_INFO || n == ZEND_JIT_TRACE_DO_ICALL) {
			q++;
			continue;
		}
		break;
	}
	*pp = q;
	return 1;
}

static int zend_jit_cb_cv_src(uint8_t type, uint32_t var, uint32_t npass)
{
	if (type != IS_CV) {
		return -2;
	}
	if (npass >= 1 && var == EX_NUM_TO_VAR(0)) {
		return 0;
	}
	if (npass >= 2 && var == EX_NUM_TO_VAR(1)) {
		return 1;
	}
	return -2;
}

static bool zend_jit_cb_const_long(const zend_op *op, int which, zend_long *out)
{
	znode_op node = which == 1 ? op->op1 : op->op2;
	zval *zv = RT_CONSTANT(op, node);
	if (Z_TYPE_P(zv) != IS_LONG) {
		return false;
	}
	*out = Z_LVAL_P(zv);
	return true;
}

static bool zend_jit_cb_decode_op(const zend_op *op, uint32_t npass, zend_jit_cb_body *body)
{
	int s1, s2;
	bool unary = false;

	switch (op->opcode) {
		case ZEND_BOOL:
		case ZEND_BOOL_NOT:
			unary = true;
			break;
		case ZEND_ADD:
		case ZEND_SUB:
		case ZEND_MUL:
		case ZEND_SPACESHIP:
		case ZEND_IS_SMALLER:
		case ZEND_IS_SMALLER_OR_EQUAL:
		case ZEND_IS_EQUAL:
		case ZEND_IS_NOT_EQUAL:
		case ZEND_IS_IDENTICAL:
		case ZEND_IS_NOT_IDENTICAL:
			break;
		default:
			return false;
	}
	if (!(op->result_type & (IS_TMP_VAR|IS_VAR))) {
		return false;
	}
	if (op->op1_type == IS_CONST) {
		if (!zend_jit_cb_const_long(op, 1, &body->c1)) {
			return false;
		}
		s1 = -1;
	} else {
		s1 = zend_jit_cb_cv_src(op->op1_type, op->op1.var, npass);
		if (s1 < 0) {
			return false;
		}
	}
	if (unary) {
		s2 = -2;
	} else if (op->op2_type == IS_CONST) {
		if (!zend_jit_cb_const_long(op, 2, &body->c2)) {
			return false;
		}
		s2 = -1;
	} else {
		s2 = zend_jit_cb_cv_src(op->op2_type, op->op2.var, npass);
		if (s2 < 0) {
			return false;
		}
	}
	body->kind = ZEND_JIT_CB_BODY_OP;
	body->opcode = op->opcode;
	body->op1 = (int8_t) s1;
	body->op2 = (int8_t) s2;
	return true;
}

static bool zend_jit_cb_match_body(const zend_op_array  *op_array,
                                   uint32_t              npass,
                                   zend_jit_cb_body     *body)
{
	const zend_op *op, *end, *calc;
	uint32_t recvs = 0;

	memset(body, 0, sizeof(*body));
	if (!op_array || op_array->type != ZEND_USER_FUNCTION) {
		return false;
	}
	if (op_array->fn_flags & (ZEND_ACC_HAS_TYPE_HINTS|ZEND_ACC_HAS_RETURN_TYPE
	 | ZEND_ACC_GENERATOR|ZEND_ACC_ABSTRACT|ZEND_ACC_VARIADIC
	 | ZEND_ACC_DEPRECATED|ZEND_ACC_CALL_VIA_TRAMPOLINE)) {
		return false;
	}
	if (op_array->static_variables) {
		return false;
	}
	if (op_array->required_num_args > npass || op_array->num_args != npass) {
		return false;
	}
	op = op_array->opcodes;
	end = op + op_array->last;
	while (op < end && (op->opcode == ZEND_RECV || op->opcode == ZEND_NOP
	 || op->opcode == ZEND_EXT_STMT || op->opcode == ZEND_TICKS)) {
		if (op->opcode == ZEND_RECV) {
			recvs++;
		}
		op++;
	}
	if (recvs != npass || op >= end) {
		return false;
	}
	if (op->opcode == ZEND_RETURN) {
		if (npass < 1 || op->op1_type != IS_CV || op->op1.var != EX_NUM_TO_VAR(0)) {
			return false;
		}
		body->kind = ZEND_JIT_CB_BODY_ID;
		op++;
	} else {
		calc = op;
		if (!zend_jit_cb_decode_op(calc, npass, body)) {
			return false;
		}
		op++;
		while (op < end && (op->opcode == ZEND_NOP || op->opcode == ZEND_EXT_STMT || op->opcode == ZEND_TICKS)) {
			op++;
		}
		if (op >= end || op->opcode != ZEND_RETURN) {
			return false;
		}
		if (op->op1_type != calc->result_type || op->op1.var != calc->result.var) {
			return false;
		}
		op++;
	}
	while (op < end) {
		if (op->opcode != ZEND_NOP && op->opcode != ZEND_EXT_STMT && op->opcode != ZEND_TICKS) {
			return false;
		}
		op++;
	}
	return body->kind != ZEND_JIT_CB_BODY_NONE;
}

static bool zend_jit_cb_by_ref(const zend_function *f, uint32_t npass)
{
	uint32_t i, n;

	if (!f) {
		return true;
	}
	n = f->common.num_args;
	if (!f->common.arg_info) {
		return n != 0 || (f->common.fn_flags & ZEND_ACC_VARIADIC) != 0;
	}
	for (i = 0; i < n && i < npass; i++) {
		if (ZEND_ARG_SEND_MODE(&f->common.arg_info[i]) != ZEND_SEND_BY_VAL) {
			return true;
		}
	}
	if ((f->common.fn_flags & ZEND_ACC_VARIADIC)
	 && ZEND_ARG_SEND_MODE(&f->common.arg_info[n]) != ZEND_SEND_BY_VAL) {
		return true;
	}
	return false;
}

static void zend_jit_fcc_cleanup(zend_fcall_info_cache *fcc)
{
	if (fcc->closure) {
		OBJ_RELEASE(fcc->closure);
		fcc->closure = NULL;
	}
	zend_release_fcall_info_cache(fcc);
}

static bool zend_jit_cb_resolve(const zend_op_array  *op_array,
                                const zend_ssa       *fn_ssa,
                                const zend_op        *cb_send,
                                uint32_t              npass,
                                zend_jit_cb_target   *target,
                                zend_jit_cb_body     *body)
{
	memset(target, 0, sizeof(*target));
	body->kind = ZEND_JIT_CB_BODY_NONE;
	if (cb_send->op1_type == IS_CONST) {
		zval *zv = RT_CONSTANT(cb_send, cb_send->op1);
		zend_fcall_info_cache fcc;
		char *error = NULL;
		zend_function *fn;

		if (Z_TYPE_P(zv) != IS_STRING || zend_string_equals_literal(Z_STR_P(zv), "")) {
			return false;
		}
		memset(&fcc, 0, sizeof(fcc));
		if (!zend_is_callable_ex(zv, NULL, IS_CALLABLE_SUPPRESS_DEPRECATIONS, NULL, &fcc, &error)) {
			if (error) {
				efree(error);
			}
			zend_jit_fcc_cleanup(&fcc);
			return false;
		}
		if (error) {
			efree(error);
		}
		fn = fcc.function_handler;
		if (!fn || fcc.object || fcc.closure || (fn->common.fn_flags & ZEND_ACC_CALL_VIA_TRAMPOLINE)) {
			zend_jit_fcc_cleanup(&fcc);
			return false;
		}
		if (fn->type != ZEND_USER_FUNCTION && fn->type != ZEND_INTERNAL_FUNCTION) {
			zend_jit_fcc_cleanup(&fcc);
			return false;
		}
		if ((fn->common.fn_flags & (ZEND_ACC_GENERATOR|ZEND_ACC_ABSTRACT|ZEND_ACC_CALL_VIA_TRAMPOLINE))
		 || (fcc.called_scope && !(fn->common.fn_flags & ZEND_ACC_STATIC) && fn->common.scope)) {
			zend_jit_fcc_cleanup(&fcc);
			return false;
		}
		if (fn->type == ZEND_USER_FUNCTION && zend_jit_may_be_modified(fn, op_array)) {
			zend_jit_fcc_cleanup(&fcc);
			return false;
		}
		if (zend_jit_cb_by_ref(fn, npass)) {
			zend_jit_fcc_cleanup(&fcc);
			return false;
		}
		target->func = fn;
		target->scope = fcc.called_scope;
		if (fn->type == ZEND_USER_FUNCTION) {
			target->user = &fn->op_array;
			zend_jit_cb_match_body(target->user, npass, body);
		}
		return true;
	}

	if (!fn_ssa || !fn_ssa->ops || !fn_ssa->vars) {
		return false;
	}
	{
		int var = fn_ssa->ops[cb_send - op_array->opcodes].op1_use;
		int def;
		const zend_op *def_op;
		const zend_op_array *lambda;

		if (var < 0) {
			return false;
		}
		if (fn_ssa->vars[var].definition_phi || fn_ssa->vars[var].alias != NO_ALIAS) {
			return false;
		}
		def = fn_ssa->vars[var].definition;
		if (def < 0) {
			return false;
		}
		def_op = &op_array->opcodes[def];
		if (def_op->opcode == ZEND_ASSIGN || def_op->opcode == ZEND_QM_ASSIGN) {
			int src = fn_ssa->ops[def].op1_use;
			if (src < 0 || fn_ssa->vars[src].definition_phi || fn_ssa->vars[src].alias != NO_ALIAS) {
				return false;
			}
			def = fn_ssa->vars[src].definition;
			if (def < 0) {
				return false;
			}
			def_op = &op_array->opcodes[def];
		}
		if (def_op->opcode != ZEND_DECLARE_LAMBDA_FUNCTION) {
			return false;
		}
		if (!op_array->dynamic_func_defs || def_op->op2.num >= op_array->num_dynamic_func_defs) {
			return false;
		}
		lambda = op_array->dynamic_func_defs[def_op->op2.num];
		if (!lambda || zend_jit_cb_by_ref((const zend_function *) lambda, npass)) {
			return false;
		}
		if (lambda->fn_flags & (ZEND_ACC_GENERATOR|ZEND_ACC_ABSTRACT|ZEND_ACC_CALL_VIA_TRAMPOLINE)) {
			return false;
		}
		target->closure = true;
		target->user = lambda;
		if (!zend_jit_may_be_modified((const zend_function *) lambda, op_array)) {
			zend_jit_cb_match_body(lambda, npass, body);
		}
		return true;
	}
}

static ir_ref zend_jit_idx_addr(zend_jit_ctx *jit, ir_ref index)
{
	if (sizeof(void *) == 8) {
		return ir_ZEXT_A(index);
	}
	return ir_BITCAST_A(index);
}

static ir_ref zend_jit_zval_at(zend_jit_ctx *jit, ir_ref base, ir_ref index)
{
	return ir_ADD_A(base, ir_MUL_A(zend_jit_idx_addr(jit, index), ir_CONST_ADDR(sizeof(zval))));
}

static ir_ref zend_jit_bucket_at(zend_jit_ctx *jit, ir_ref base, ir_ref index)
{
	return ir_ADD_A(base, ir_MUL_A(zend_jit_idx_addr(jit, index), ir_CONST_ADDR(sizeof(Bucket))));
}

static void zend_jit_emit_interrupt(zend_jit_ctx *jit)
{
	ir_ref ifi = ir_IF(ir_LOAD_U8(jit_EG(vm_interrupt)));
	ir_IF_TRUE_cold(ifi);
	ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_fcall_interrupt), jit_FP(jit));
	ir_MERGE_WITH_EMPTY_FALSE(ifi);
}

static void zend_jit_emit_release(zend_jit_ctx *jit, const zend_op *op)
{
	zend_jit_addr addr;
	if (!op || !(op->op1_type & (IS_VAR|IS_TMP_VAR))) {
		return;
	}
	addr = OP_ADDR(op, op1_type, op1);
	jit_ZVAL_PTR_DTOR(jit, addr, MAY_BE_ANY|MAY_BE_RC1|MAY_BE_RCN|MAY_BE_REF, false, op);
	jit_set_Z_TYPE_INFO(jit, addr, IS_UNDEF);
}

static void zend_jit_cb_ijmp(zend_jit_ctx *jit, const zend_op *do_op)
{
	if (do_op->result_type & (IS_TMP_VAR|IS_VAR)) {
		ir_IJMP(jit_STUB_ADDR(jit, jit_stub_exception_handler_undef));
	} else {
		ir_IJMP(jit_STUB_ADDR(jit, jit_stub_exception_handler));
	}
}

static void zend_jit_cb_fail(zend_jit_ctx   *jit,
                             const zend_op  *do_op,
                             ir_ref          dst,
                             uint32_t        free_dst,
                             ir_ref          pinned,
                             ir_ref          partial,
                             const zend_op  *cb,
                             const zend_op  *arr)
{
	if (partial) {
		ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_destroy_ht), partial);
	}
	if (pinned) {
		ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_ht_unpin), pinned);
	}
	zend_jit_emit_release(jit, cb);
	zend_jit_emit_release(jit, arr);
	if (free_dst && dst) {
		ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_efree), dst);
	}
	zend_jit_cb_ijmp(jit, do_op);
}

static ir_ref zend_jit_emit_spaceship(zend_jit_ctx *jit, ir_ref a, ir_ref b)
{
	ir_ref vals = IR_UNUSED;
	ir_ref if_lt = ir_IF(ir_LT(a, b));
	ir_IF_TRUE(if_lt);
	ir_END_PHI_list(vals, ir_CONST_I32(-1));
	ir_IF_FALSE(if_lt);
	{
		ir_ref if_gt = ir_IF(ir_GT(a, b));
		ir_IF_TRUE(if_gt);
		ir_END_PHI_list(vals, ir_CONST_I32(1));
		ir_IF_FALSE(if_gt);
		ir_END_PHI_list(vals, ir_CONST_I32(0));
	}
	return ir_PHI_list(vals);
}

static ir_ref zend_jit_load_body_long(zend_jit_ctx  *jit,
                                      int            src,
                                      zend_long      c,
                                      ir_ref         arg0,
                                      ir_ref         arg1)
{
	if (src < 0) {
		return ir_CONST_LONG(c);
	}
	return ir_LOAD_L(src == 0 ? arg0 : arg1);
}

static ir_ref zend_jit_emit_bool_op(zend_jit_ctx *jit, ir_ref a, ir_ref b, uint8_t opcode)
{
	switch (opcode) {
		case ZEND_IS_SMALLER:
			return ir_LT(a, b);
		case ZEND_IS_SMALLER_OR_EQUAL:
			return ir_LE(a, b);
		case ZEND_IS_EQUAL:
		case ZEND_IS_IDENTICAL:
			return ir_EQ(a, b);
		case ZEND_IS_NOT_EQUAL:
		case ZEND_IS_NOT_IDENTICAL:
			return ir_NE(a, b);
		case ZEND_BOOL:
			return ir_NE(a, ir_CONST_LONG(0));
		case ZEND_BOOL_NOT:
			return ir_EQ(a, ir_CONST_LONG(0));
		default:
			return ir_NE(a, ir_CONST_LONG(0));
	}
}

static bool zend_jit_cb_is_bool_op(uint8_t opcode)
{
	return opcode == ZEND_IS_SMALLER || opcode == ZEND_IS_SMALLER_OR_EQUAL
		|| opcode == ZEND_IS_EQUAL || opcode == ZEND_IS_NOT_EQUAL
		|| opcode == ZEND_IS_IDENTICAL || opcode == ZEND_IS_NOT_IDENTICAL
		|| opcode == ZEND_BOOL || opcode == ZEND_BOOL_NOT;
}

static bool zend_jit_cb_is_arith_op(uint8_t opcode)
{
	return opcode == ZEND_ADD || opcode == ZEND_SUB || opcode == ZEND_MUL;
}

static void zend_jit_emit_push_long(zend_jit_ctx *jit,
                                    int           kind,
                                    ir_ref        out,
                                    ir_ref     packed_bucket,
                                    ir_ref     idx,
                                    ir_ref     key_bucket,
                                    zend_long  unused,
                                    ir_ref     value,
                                    int        is_bool)
{
	if (kind == ZEND_JIT_CB_MAP) {
		if (packed_bucket) {
			if (is_bool) {
				ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_packed_append_bool), out, ir_ZEXT_U32(value));
			} else {
				ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_packed_append_long), out, value);
			}
		} else if (is_bool) {
			ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_hash_insert_bool), out, key_bucket, ir_ZEXT_U32(value));
		} else {
			ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_hash_insert_long), out, key_bucket, value);
		}
	} else if (packed_bucket) {
		ir_ref keep = is_bool ? ir_ZEXT_U32(value) : ir_ZEXT_U32(ir_NE(value, ir_CONST_LONG(0)));
		ir_CALL_4(IR_VOID, ir_CONST_FC_FUNC(zend_jit_filter_packed), out, idx, packed_bucket, keep);
	} else {
		ir_ref keep = is_bool ? ir_ZEXT_U32(value) : ir_ZEXT_U32(ir_NE(value, ir_CONST_LONG(0)));
		ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_filter_bucket), out, key_bucket, keep);
	}
	(void) unused;
}

static void zend_jit_emit_arith(zend_jit_ctx            *jit,
                                int                      kind,
                                const zend_jit_cb_body  *body,
                                ir_ref                   a,
                                ir_ref                   b,
                                ir_ref                   out,
                                ir_ref                   elem,
                                ir_ref                   idx,
                                ir_ref                   bucket,
                                int                      packed)
{
	ir_ref res;
	ir_ref done = IR_UNUSED;

	if (body->opcode == ZEND_SUB) {
		res = ir_SUB_OV_L(a, b);
	} else if (body->opcode == ZEND_MUL) {
		res = ir_MUL_OV_L(a, b);
	} else {
		res = ir_ADD_OV_L(a, b);
	}
	{
		ir_ref ifo = ir_IF(ir_OVERFLOW(res));
		ir_IF_TRUE_cold(ifo);
		{
			ir_ref d;
			if (body->opcode == ZEND_SUB) {
				d = ir_SUB_D(ir_INT2D(a), ir_INT2D(b));
			} else if (body->opcode == ZEND_MUL) {
				d = ir_MUL_D(ir_INT2D(a), ir_INT2D(b));
			} else {
				d = ir_ADD_D(ir_INT2D(a), ir_INT2D(b));
			}
			if (kind == ZEND_JIT_CB_MAP) {
				if (packed) {
					ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_packed_append_double), out, d);
				} else {
					ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_hash_insert_double), out, bucket, d);
				}
			} else if (packed) {
				ir_CALL_4(IR_VOID, ir_CONST_FC_FUNC(zend_jit_filter_packed), out, idx, elem, ir_CONST_U32(1));
			} else {
				ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_filter_bucket), out, bucket, ir_CONST_U32(1));
			}
		}
		ir_END_list(done);
		ir_IF_FALSE(ifo);
		zend_jit_emit_push_long(jit, kind, out, packed ? elem : IR_UNUSED, idx, bucket, 0, res, 0);
		ir_END_list(done);
		ir_MERGE_list(done);
	}
}

static ir_ref zend_jit_emit_cmp_vals(zend_jit_ctx              *jit,
                                     const zend_jit_cb_target  *target,
                                     ir_ref                     obj,
                                     ir_ref                     left,
                                     ir_ref                     right,
                                     bool                       inline_longs)
{
	if (inline_longs) {
		return zend_jit_emit_spaceship(jit, ir_LOAD_L(left), ir_LOAD_L(right));
	}
	if (target->closure) {
		return ir_CALL_3(IR_I32, ir_CONST_FC_FUNC(zend_jit_cb_cmp_closure), obj, left, right);
	}
	return ir_CALL_5(IR_I32, ir_CONST_FC_FUNC(zend_jit_cb_cmp),
		ir_CONST_ADDR(target->func), ir_CONST_ADDR(target->obj), ir_CONST_ADDR(target->scope), left, right);
}

static ir_ref zend_jit_emit_invoke1(zend_jit_ctx              *jit,
                                    const zend_jit_cb_target  *target,
                                    ir_ref                     obj,
                                    ir_ref                     arg,
                                    ir_ref                     retval)
{
	if (target->closure) {
		return ir_CALL_3(IR_I32, ir_CONST_FC_FUNC(zend_jit_cb_invoke_closure), obj, arg, retval);
	}
	return ir_CALL_5(IR_I32, ir_CONST_FC_FUNC(zend_jit_cb_invoke),
		ir_CONST_ADDR(target->func), ir_CONST_ADDR(target->obj), ir_CONST_ADDR(target->scope), arg, retval);
}

static void zend_jit_emit_copy_range(zend_jit_ctx *jit, ir_ref src, ir_ref from, ir_ref to, ir_ref dst, ir_ref at)
{
	ir_ref loop = ir_LOOP_BEGIN(ir_END());
	ir_ref i = ir_PHI_2(IR_U32, from, IR_UNUSED);
	ir_ref j = ir_PHI_2(IR_U32, at, IR_UNUSED);
	ir_ref ifc = ir_IF(ir_ULT(i, to));
	ir_IF_TRUE(ifc);
	ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_move), zend_jit_zval_at(jit, dst, j), zend_jit_zval_at(jit, src, i));
	ir_PHI_SET_OP(i, 2, ir_ADD_U32(i, ir_CONST_U32(1)));
	ir_PHI_SET_OP(j, 2, ir_ADD_U32(j, ir_CONST_U32(1)));
	ir_MERGE_SET_OP(loop, 2, ir_LOOP_END());
	ir_IF_FALSE(ifc);
}

static ir_ref zend_jit_sat_add_min(zend_jit_ctx *jit, ir_ref a, ir_ref b, ir_ref n)
{
	ir_ref sum = ir_ADD_U32(a, b);
	ir_ref vals = IR_UNUSED;
	ir_ref ov = ir_IF(ir_ULT(sum, a));
	ir_IF_TRUE(ov);
	ir_END_PHI_list(vals, n);
	ir_IF_FALSE(ov);
	ir_END_PHI_list(vals, ir_MIN_U32(sum, n));
	return ir_PHI_list(vals);
}

static void zend_jit_emit_merge(zend_jit_ctx              *jit,
                                const zend_jit_cb_target  *target,
                                ir_ref                     cmp_obj,
                                bool                       longs,
                                ir_ref                     src,
                                ir_ref                     tmp,
                                ir_ref                     left,
                                ir_ref                     mid,
                                ir_ref                     right)
{
	ir_ref loop = ir_LOOP_BEGIN(ir_END());
	ir_ref p = ir_PHI_2(IR_U32, left, IR_UNUSED);
	ir_ref q = ir_PHI_2(IR_U32, mid, IR_UNUSED);
	ir_ref k = ir_PHI_2(IR_U32, left, IR_UNUSED);
	ir_ref if_p = ir_IF(ir_ULT(p, mid));
	ir_ref tails = IR_UNUSED;

	ir_IF_FALSE(if_p);
	zend_jit_emit_copy_range(jit, src, q, right, tmp, k);
	ir_END_list(tails);
	ir_IF_TRUE(if_p);
	{
		ir_ref if_q = ir_IF(ir_ULT(q, right));
		ir_IF_FALSE(if_q);
		zend_jit_emit_copy_range(jit, src, p, mid, tmp, k);
		ir_END_list(tails);
		ir_IF_TRUE(if_q);
		{
			ir_ref lp = zend_jit_zval_at(jit, src, p);
			ir_ref rp = zend_jit_zval_at(jit, src, q);
			ir_ref cmp = zend_jit_emit_cmp_vals(jit, target, cmp_obj, lp, rp, longs);
			ir_ref if_le = ir_IF(ir_LE(cmp, ir_CONST_I32(0)));
			ir_ref took = IR_UNUSED;
			ir_ref take_left;
			ir_IF_TRUE(if_le);
			ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_move), zend_jit_zval_at(jit, tmp, k), lp);
			ir_END_PHI_list(took, ir_CONST_U32(1));
			ir_IF_FALSE(if_le);
			ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_move), zend_jit_zval_at(jit, tmp, k), rp);
			ir_END_PHI_list(took, ir_CONST_U32(0));
			take_left = ir_PHI_list(took);
			ir_PHI_SET_OP(p, 2, ir_ADD_U32(p, take_left));
			ir_PHI_SET_OP(q, 2, ir_ADD_U32(q, ir_SUB_U32(ir_CONST_U32(1), take_left)));
			ir_PHI_SET_OP(k, 2, ir_ADD_U32(k, ir_CONST_U32(1)));
			ir_MERGE_SET_OP(loop, 2, ir_LOOP_END());
		}
	}
	ir_MERGE_list(tails);
	(void) cmp_obj;
}

static void zend_jit_emit_usort(zend_jit_ctx              *jit,
                                const zend_op             *do_op,
                                const zend_op             *cb_send,
                                const zend_op             *arr_send,
                                const zend_jit_cb_target  *target,
                                const zend_jit_cb_body    *body,
                                bool                       longs)
{
	zend_jit_addr arr_addr = OP_ADDR(arr_send, op1_type, op1);
	ir_ref arr = jit_ZVAL_ADDR(jit, arr_addr);
	ir_ref dst = IR_UNUSED;
	uint32_t is_cv = do_op->result_type == IS_CV;
	uint32_t free_dst = 0;
	ir_ref obj = IR_UNUSED;
	ir_ref if_ty, if_buf;
	ir_ref done = IR_UNUSED;
	bool inline_cmp = longs && body->kind == ZEND_JIT_CB_BODY_OP && body->opcode == ZEND_SPACESHIP
		&& body->op1 == 0 && body->op2 == 1;

	if (do_op->result_type & (IS_TMP_VAR|IS_VAR|IS_CV)) {
		dst = jit_ZVAL_ADDR(jit, OP_ADDR(do_op, result_type, result));
	}
	if (target->closure) {
		ir_ref caddr = jit_ZVAL_ADDR(jit, OP_ADDR(cb_send, op1_type, op1));
		ir_ref if_obj = ir_IF(ir_EQ(jit_Z_TYPE(jit, OP_ADDR(cb_send, op1_type, op1)), ir_CONST_U8(IS_OBJECT)));
		ir_IF_FALSE_cold(if_obj);
		ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_throw_bad_cb), ir_CONST_U32(2));
		zend_jit_emit_release(jit, cb_send);
		zend_jit_cb_ijmp(jit, do_op);
		ir_IF_TRUE(if_obj);
		obj = ir_LOAD_A(caddr);
	}

	if_ty = ir_IF(ir_EQ(jit_Z_TYPE(jit, arr_addr), ir_CONST_U8(IS_ARRAY)));
	ir_IF_FALSE_cold(if_ty);
	ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_throw_not_array), arr, ir_CONST_U32(1));
	zend_jit_emit_release(jit, cb_send);
	zend_jit_cb_ijmp(jit, do_op);
	ir_IF_TRUE(if_ty);

	if (!inline_cmp) {
		ir_CALL(IR_VOID, ir_CONST_FC_FUNC(zend_jit_cmp_dep_reset));
	}
	{
		ir_ref buf = ir_CALL_1(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_usort_prepare), arr);
		if_buf = ir_IF(buf);
		ir_IF_FALSE(if_buf);
		if (dst) {
			ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_store_true), dst, ir_CONST_U32(is_cv));
		}
		ir_END_list(done);
		ir_IF_TRUE(if_buf);
		{
			ir_ref n = ir_LOAD_U32(ir_ADD_OFFSET(buf, offsetof(zend_jit_usort_buf, n)));
			ir_ref src0 = ir_LOAD_A(ir_ADD_OFFSET(buf, offsetof(zend_jit_usort_buf, a)));
			ir_ref tmp0 = ir_LOAD_A(ir_ADD_OFFSET(buf, offsetof(zend_jit_usort_buf, b)));
			ir_ref loop = ir_LOOP_BEGIN(ir_END());
			ir_ref width = ir_PHI_2(IR_U32, ir_CONST_U32(1), IR_UNUSED);
			ir_ref src = ir_PHI_2(IR_ADDR, src0, IR_UNUSED);
			ir_ref tmp = ir_PHI_2(IR_ADDR, tmp0, IR_UNUSED);
			ir_ref if_w = ir_IF(ir_ULT(width, n));

			ir_IF_TRUE(if_w);
			zend_jit_emit_interrupt(jit);
			{
				ir_ref iloop = ir_LOOP_BEGIN(ir_END());
				ir_ref i = ir_PHI_2(IR_U32, ir_CONST_U32(0), IR_UNUSED);
				ir_ref if_i = ir_IF(ir_ULT(i, n));
				ir_IF_TRUE(if_i);
				{
					ir_ref mid = zend_jit_sat_add_min(jit, i, width, n);
					ir_ref right = zend_jit_sat_add_min(jit, mid, width, n);
					zend_jit_emit_merge(jit, target, obj, inline_cmp, src, tmp, i, mid, right);
					ir_PHI_SET_OP(i, 2, right);
				}
				ir_MERGE_SET_OP(iloop, 2, ir_LOOP_END());
				ir_IF_FALSE(if_i);
			}
			{
				ir_ref next_w, vals = IR_UNUSED;
				ir_ref wide = ir_IF(ir_UGT(width, ir_CONST_U32(0x7fffffff)));
				ir_IF_TRUE(wide);
				ir_END_PHI_list(vals, n);
				ir_IF_FALSE(wide);
				ir_END_PHI_list(vals, ir_SHL_U32(width, ir_CONST_U32(1)));
				next_w = ir_PHI_list(vals);
				ir_PHI_SET_OP(width, 2, next_w);
				ir_PHI_SET_OP(src, 2, tmp);
				ir_PHI_SET_OP(tmp, 2, src);
				ir_MERGE_SET_OP(loop, 2, ir_LOOP_END());
			}
			ir_IF_FALSE(if_w);
			ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_usort_finish), arr, buf, src);
			{
				ir_ref ifex = ir_IF(ir_LOAD_A(jit_EG_exception(jit)));
				ir_IF_TRUE_cold(ifex);
				zend_jit_emit_release(jit, cb_send);
				zend_jit_cb_ijmp(jit, do_op);
				ir_IF_FALSE(ifex);
			}
			if (dst) {
				ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_store_true), dst, ir_CONST_U32(is_cv));
			}
			ir_END_list(done);
		}
		ir_MERGE_list(done);
	}
	zend_jit_emit_release(jit, cb_send);
	(void) free_dst;
	(void) obj;
}

static void zend_jit_emit_apply(zend_jit_ctx              *jit,
                                int                        kind,
                                const zend_jit_cb_target  *target,
                                const zend_jit_cb_body    *body,
                                bool                       longs,
                                ir_ref                     obj,
                                ir_ref                     retval,
                                ir_ref                     out,
                                ir_ref                     elem,
                                ir_ref                     idx,
                                ir_ref                     bucket,
                                int                        packed,
                                const zend_op             *do_op,
                                const zend_op             *cb_send,
                                const zend_op             *arr_send,
                                ir_ref                     dst,
                                uint32_t                   free_dst,
                                ir_ref                     pinned)
{
	int use_body = longs && body->kind != ZEND_JIT_CB_BODY_NONE && kind != ZEND_JIT_CB_USORT;
	if (kind == ZEND_JIT_CB_USORT) {
		return;
	}
	if (body->kind == ZEND_JIT_CB_BODY_OP && body->opcode == ZEND_SPACESHIP && kind != ZEND_JIT_CB_USORT) {
		use_body = longs;
	}
	if (body->kind == ZEND_JIT_CB_BODY_ID) {
		use_body = 1;
	} else if (body->kind == ZEND_JIT_CB_BODY_OP && !longs) {
		use_body = 0;
	}
	if (!use_body) {
		ir_ref ok = zend_jit_emit_invoke1(jit, target, obj, elem, retval);
		ir_ref if_ok = ir_IF(ir_NE(ok, ir_CONST_I32(0)));
		ir_IF_FALSE_cold(if_ok);
		if (retval) {
			ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_dtor_undef), retval);
			ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_efree), retval);
		}
		zend_jit_cb_fail(jit, do_op, dst, free_dst, pinned, out, cb_send, arr_send);
		ir_IF_TRUE(if_ok);
		if (kind == ZEND_JIT_CB_MAP) {
			if (packed) {
				ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_packed_append), out, retval);
			} else {
				ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_hash_insert), out, bucket, retval);
			}
		} else {
			ir_ref keep = ir_CALL_1(IR_U32, ir_CONST_FC_FUNC(zend_jit_is_true_consume), retval);
			if (packed) {
				ir_CALL_4(IR_VOID, ir_CONST_FC_FUNC(zend_jit_filter_packed), out, idx, elem, keep);
			} else {
				ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_filter_bucket), out, bucket, keep);
			}
		}
		return;
	}

	zend_jit_emit_interrupt(jit);
	if (body->kind == ZEND_JIT_CB_BODY_ID) {
		if (kind == ZEND_JIT_CB_MAP) {
			if (longs) {
				if (packed) {
					ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_packed_append_long), out, ir_LOAD_L(elem));
				} else {
					ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_hash_insert_long), out, bucket, ir_LOAD_L(elem));
				}
			} else if (packed) {
				ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_packed_append_copy), out, elem);
			} else {
				ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_hash_insert_copy), out, bucket);
			}
		} else {
			ir_ref keep;
			{
				ir_ref if_long = ir_IF(ir_EQ(jit_Z_TYPE_ref(jit, elem), ir_CONST_U8(IS_LONG)));
				ir_ref vals = IR_UNUSED;
				ir_IF_TRUE(if_long);
				ir_END_PHI_list(vals, ir_ZEXT_U32(ir_NE(ir_LOAD_L(elem), ir_CONST_LONG(0))));
				ir_IF_FALSE(if_long);
				ir_END_PHI_list(vals, ir_CALL_1(IR_U32, ir_CONST_FC_FUNC(zend_jit_zval_is_true), elem));
				keep = ir_PHI_list(vals);
			}
			if (packed) {
				ir_CALL_4(IR_VOID, ir_CONST_FC_FUNC(zend_jit_filter_packed), out, idx, elem, keep);
			} else {
				ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_filter_bucket), out, bucket, keep);
			}
		}
		return;
	}

	{
		ir_ref a = zend_jit_load_body_long(jit, body->op1, body->c1, elem, elem);
		ir_ref b = body->op2 == -2 ? ir_CONST_LONG(0)
				: zend_jit_load_body_long(jit, body->op2, body->c2, elem, elem);
		if (body->opcode == ZEND_SPACESHIP) {
			ir_ref s = zend_jit_emit_spaceship(jit, a, b);
			ir_ref l = sizeof(zend_long) == 8 ? ir_SEXT_L(s) : s;
			zend_jit_emit_push_long(jit, kind, out, packed ? elem : IR_UNUSED, idx, bucket, 0, l, 0);
		} else if (zend_jit_cb_is_arith_op(body->opcode)) {
			zend_jit_emit_arith(jit, kind, body, a, b, out, elem, idx, bucket, packed);
		} else if (zend_jit_cb_is_bool_op(body->opcode)) {
			ir_ref bit = zend_jit_emit_bool_op(jit, a, b, body->opcode);
			zend_jit_emit_push_long(jit, kind, out, packed ? elem : IR_UNUSED, idx, bucket, 0, bit, 1);
		}
	}
}

static ir_ref zend_jit_emit_packed_iter(zend_jit_ctx              *jit,
                                        int                        kind,
                                        const zend_op             *do_op,
                                        const zend_op             *cb_send,
                                        const zend_op             *arr_send,
                                        const zend_jit_cb_target  *target,
                                        const zend_jit_cb_body    *body,
                                        bool                       longs,
                                        ir_ref                     obj,
                                        ir_ref                     retval,
                                        ir_ref                     dst,
                                        uint32_t                   free_dst,
                                        ir_ref                     pinned);
static ir_ref zend_jit_emit_hash_iter(zend_jit_ctx              *jit,
                                      int                        kind,
                                      const zend_op             *do_op,
                                      const zend_op             *cb_send,
                                      const zend_op             *arr_send,
                                      const zend_jit_cb_target  *target,
                                      const zend_jit_cb_body    *body,
                                      bool                       longs,
                                      ir_ref                     obj,
                                      ir_ref                     retval,
                                      ir_ref                     dst,
                                      uint32_t                   free_dst,
                                      ir_ref                     pinned);

static void zend_jit_emit_array_loop(zend_jit_ctx              *jit,
                                     int                        kind,
                                     const zend_op             *do_op,
                                     const zend_op             *cb_send,
                                     const zend_op             *arr_send,
                                     const zend_jit_cb_target  *target,
                                     const zend_jit_cb_body    *body,
                                     bool                       longs,
                                     bool                       packed_only,
                                     bool                       hash_only)
{
	zend_jit_addr arr_addr = OP_ADDR(arr_send, op1_type, op1);
	ir_ref arr = jit_ZVAL_ADDR(jit, arr_addr);
	ir_ref dst, pinned, nels, if_empty, after = IR_UNUSED;
	uint32_t is_cv = do_op->result_type == IS_CV;
	uint32_t free_dst = 0;
	ir_ref obj = IR_UNUSED;
	ir_ref retval = IR_UNUSED;
	uint32_t arg_num = kind == ZEND_JIT_CB_MAP ? 2 : 1;
	uint32_t cb_arg = kind == ZEND_JIT_CB_MAP ? 1 : 2;

	if (do_op->result_type & (IS_TMP_VAR|IS_VAR|IS_CV)) {
		dst = jit_ZVAL_ADDR(jit, OP_ADDR(do_op, result_type, result));
	} else {
		dst = ir_CALL(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_zval_alloc));
		free_dst = 1;
	}
	if (target->closure) {
		zend_jit_addr cb_addr = OP_ADDR(cb_send, op1_type, op1);
		ir_ref if_obj = ir_IF(ir_EQ(jit_Z_TYPE(jit, cb_addr), ir_CONST_U8(IS_OBJECT)));
		ir_IF_FALSE_cold(if_obj);
		ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_throw_bad_cb), ir_CONST_U32(cb_arg));
		zend_jit_emit_release(jit, cb_send);
		zend_jit_emit_release(jit, arr_send);
		if (free_dst) {
			ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_efree), dst);
		}
		zend_jit_cb_ijmp(jit, do_op);
		ir_IF_TRUE(if_obj);
		obj = ir_LOAD_A(jit_ZVAL_ADDR(jit, cb_addr));
	}

	if (arr_send->op1_type != IS_CONST) {
		ir_ref if_ty = ir_IF(ir_EQ(jit_Z_TYPE(jit, arr_addr), ir_CONST_U8(IS_ARRAY)));
		ir_IF_FALSE_cold(if_ty);
		ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_throw_not_array), arr, ir_CONST_U32(arg_num));
		zend_jit_emit_release(jit, cb_send);
		zend_jit_emit_release(jit, arr_send);
		if (free_dst) {
			ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_efree), dst);
		}
		zend_jit_cb_ijmp(jit, do_op);
		ir_IF_TRUE(if_ty);
	}

	nels = ir_LOAD_U32(ir_ADD_OFFSET(ir_LOAD_A(arr), offsetof(zend_array, nNumOfElements)));
	if_empty = ir_IF(nels);
	ir_IF_FALSE(if_empty);
	if (kind == ZEND_JIT_CB_MAP) {
		ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_copy_result), dst, arr, ir_CONST_U32(is_cv));
	} else {
		ir_ref empty = ir_CALL_1(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_new_ht), ir_CONST_U32(0));
		ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_store_ht), dst, empty, ir_CONST_U32(is_cv));
	}
	ir_END_list(after);
	ir_IF_TRUE(if_empty);
	pinned = ir_CALL_1(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_ht_pin), arr);
	if (body->kind == ZEND_JIT_CB_BODY_NONE || (body->kind == ZEND_JIT_CB_BODY_OP && !longs)) {
		retval = ir_CALL(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_zval_alloc));
	}
	{
		ir_ref flags = ir_LOAD_U32(ir_ADD_OFFSET(pinned, offsetof(zend_array, u.flags)));
		ir_ref is_packed = ir_AND_U32(flags, ir_CONST_U32(HASH_FLAG_PACKED));
		ir_ref outs = IR_UNUSED;
		ir_ref out;
		int do_packed = !hash_only;
		int do_hash = !packed_only;

		if (do_packed && do_hash) {
			ir_ref if_p = ir_IF(is_packed);
			ir_IF_TRUE(if_p);
			ir_END_PHI_list(outs, zend_jit_emit_packed_iter(jit, kind, do_op, cb_send, arr_send,
					target, body, longs, obj, retval, dst, free_dst, pinned));
			ir_IF_FALSE(if_p);
			ir_END_PHI_list(outs, zend_jit_emit_hash_iter(jit, kind, do_op, cb_send, arr_send,
					target, body, longs, obj, retval, dst, free_dst, pinned));
			out = ir_PHI_list(outs);
		} else if (do_packed) {
			out = zend_jit_emit_packed_iter(jit, kind, do_op, cb_send, arr_send,
					target, body, longs, obj, retval, dst, free_dst, pinned);
		} else {
			out = zend_jit_emit_hash_iter(jit, kind, do_op, cb_send, arr_send,
					target, body, longs, obj, retval, dst, free_dst, pinned);
		}
		ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_store_ht), dst, out, ir_CONST_U32(is_cv));
	}
	if (retval) {
		ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_dtor_undef), retval);
		ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_efree), retval);
	}
	ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_ht_unpin), pinned);
	ir_END_list(after);
	ir_MERGE_list(after);
	zend_jit_emit_release(jit, cb_send);
	zend_jit_emit_release(jit, arr_send);
	if (free_dst) {
		ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_dtor_undef), dst);
		ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_efree), dst);
	}
}

static ir_ref zend_jit_emit_packed_iter(zend_jit_ctx              *jit,
                                        int                        kind,
                                        const zend_op             *do_op,
                                        const zend_op             *cb_send,
                                        const zend_op             *arr_send,
                                        const zend_jit_cb_target  *target,
                                        const zend_jit_cb_body    *body,
                                        bool                       longs,
                                        ir_ref                     obj,
                                        ir_ref                     retval,
                                        ir_ref                     dst,
                                        uint32_t                   free_dst,
                                        ir_ref                     pinned)
{
	ir_ref n = ir_LOAD_U32(ir_ADD_OFFSET(pinned, offsetof(zend_array, nNumUsed)));
	ir_ref out;
	ir_ref base = ir_LOAD_A(ir_ADD_OFFSET(pinned, offsetof(zend_array, arPacked)));
	ir_ref loop, i, if_i;

	if (kind == ZEND_JIT_CB_MAP) {
		out = ir_CALL_1(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_new_packed_size), n);
	} else {
		out = ir_CALL_1(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_new_ht),
				ir_LOAD_U32(ir_ADD_OFFSET(pinned, offsetof(zend_array, nNumOfElements))));
	}

	loop = ir_LOOP_BEGIN(ir_END());
	i = ir_PHI_2(IR_U32, ir_CONST_U32(0), IR_UNUSED);
	if_i = ir_IF(ir_ULT(i, n));
	ir_IF_TRUE(if_i);
	{
		ir_ref elem = zend_jit_zval_at(jit, base, i);
		ir_ref if_def = ir_IF(ir_NE(jit_Z_TYPE_ref(jit, elem), ir_CONST_U8(IS_UNDEF)));
		ir_ref step = IR_UNUSED;
		ir_IF_FALSE(if_def);
		if (kind == ZEND_JIT_CB_MAP) {
			ir_CALL_1(IR_VOID, ir_CONST_FC_FUNC(zend_jit_packed_append_undef), out);
		}
		ir_END_list(step);
		ir_IF_TRUE(if_def);
		zend_jit_emit_apply(jit, kind, target, body, longs, obj, retval, out,
				elem, i, IR_UNUSED, 1, do_op, cb_send, arr_send, dst, free_dst, pinned);
		ir_END_list(step);
		ir_MERGE_list(step);
	}
	ir_PHI_SET_OP(i, 2, ir_ADD_U32(i, ir_CONST_U32(1)));
	ir_MERGE_SET_OP(loop, 2, ir_LOOP_END());
	ir_IF_FALSE(if_i);
	return out;
}

static ir_ref zend_jit_emit_hash_iter(zend_jit_ctx              *jit,
                                      int                        kind,
                                      const zend_op             *do_op,
                                      const zend_op             *cb_send,
                                      const zend_op             *arr_send,
                                      const zend_jit_cb_target  *target,
                                      const zend_jit_cb_body    *body,
                                      bool                       longs,
                                      ir_ref                     obj,
                                      ir_ref                     retval,
                                      ir_ref                     dst,
                                      uint32_t                   free_dst,
                                      ir_ref                     pinned)
{
	ir_ref n = ir_LOAD_U32(ir_ADD_OFFSET(pinned, offsetof(zend_array, nNumUsed)));
	ir_ref out = ir_CALL_1(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_new_ht),
			ir_LOAD_U32(ir_ADD_OFFSET(pinned, offsetof(zend_array, nNumOfElements))));
	ir_ref base = ir_LOAD_A(ir_ADD_OFFSET(pinned, offsetof(zend_array, arData)));
	ir_ref loop, i, if_i;

	loop = ir_LOOP_BEGIN(ir_END());
	i = ir_PHI_2(IR_U32, ir_CONST_U32(0), IR_UNUSED);
	if_i = ir_IF(ir_ULT(i, n));
	ir_IF_TRUE(if_i);
	{
		ir_ref bucket = zend_jit_bucket_at(jit, base, i);
		ir_ref if_def = ir_IF(ir_NE(jit_Z_TYPE_ref(jit, bucket), ir_CONST_U8(IS_UNDEF)));
		ir_ref step = IR_UNUSED;
		ir_IF_FALSE(if_def);
		ir_END_list(step);
		ir_IF_TRUE(if_def);
		zend_jit_emit_apply(jit, kind, target, body, longs, obj, retval, out,
				bucket, i, bucket, 0, do_op, cb_send, arr_send, dst, free_dst, pinned);
		ir_END_list(step);
		ir_MERGE_list(step);
	}
	ir_PHI_SET_OP(i, 2, ir_ADD_U32(i, ir_CONST_U32(1)));
	ir_MERGE_SET_OP(loop, 2, ir_LOOP_END());
	ir_IF_FALSE(if_i);
	return out;
}

static const zend_op *zend_jit_inline_callback_builtin(zend_jit_ctx                *jit,
                                                       const zend_op_array         *op_array,
                                                       const zend_ssa              *fn_ssa,
                                                       const zend_jit_trace_stack  *stack,
                                                       const zend_op               *init_opline,
                                                       const zend_op               *limit)
{
	int kind = 0;
	const zend_op *cb_send = NULL, *arr_send = NULL, *do_op;
	zend_jit_cb_target target;
	zend_jit_cb_body body;
	uint32_t info = 0;
	bool proved = false;
	bool longs = false;
	uint32_t npass;

	if (ZEND_OBSERVER_ENABLED || (op_array->fn_flags & ZEND_ACC_STRICT_TYPES)) {
		return NULL;
	}
	do_op = zend_jit_callback_span(init_opline, limit, &kind, &cb_send, &arr_send);
	if (!do_op) {
		return NULL;
	}
	npass = kind == ZEND_JIT_CB_USORT ? 2 : 1;
	if (!zend_jit_cb_resolve(op_array, fn_ssa, cb_send, npass, &target, &body)) {
		return NULL;
	}
	if (arr_send->op1_type == IS_CONST) {
		zval *zv = RT_CONSTANT(arr_send, arr_send->op1);
		if (Z_TYPE_P(zv) != IS_ARRAY) {
			return NULL;
		}
		proved = true;
		info = _const_op_type(zv);
	} else if (fn_ssa && fn_ssa->ops) {
		info = _ssa_op1_info(op_array, fn_ssa, arr_send, &fn_ssa->ops[arr_send - op_array->opcodes]);
		if (info && !(info & (MAY_BE_REF|MAY_BE_UNDEF|MAY_BE_INDIRECT)) && (info & MAY_BE_ANY) == MAY_BE_ARRAY) {
			proved = true;
		}
	}
	if (!proved && stack && arr_send->op1_type != IS_CONST) {
		uint8_t t = STACK_TYPE(stack, EX_VAR_TO_NUM(arr_send->op1.var));
		if (t == IS_ARRAY) {
			proved = true;
		}
	}
	if (!proved) {
		return NULL;
	}
	if (kind == ZEND_JIT_CB_USORT && arr_send->op1_type != IS_CV) {
		return NULL;
	}
	longs = info && !(info & MAY_BE_ARRAY_OF_REF)
	 && (info & (MAY_BE_ARRAY_OF_ANY|MAY_BE_ARRAY_OF_REF)) == MAY_BE_ARRAY_OF_LONG;

	jit_SET_EX_OPLINE(jit, do_op);
	if (kind == ZEND_JIT_CB_USORT) {
		zend_jit_emit_usort(jit, do_op, cb_send, arr_send, &target, &body, longs);
	} else {
		zend_jit_emit_array_loop(jit, kind, do_op, cb_send, arr_send, &target, &body, longs,
			info && MAY_BE_PACKED_ONLY(info), info && MAY_BE_HASH_ONLY(info));
	}
	return do_op;
}
