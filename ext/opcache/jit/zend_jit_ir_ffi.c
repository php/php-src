/*
 *  +----------------------------------------------------------------------+
 *  | Zend JIT                                                             |
 *  +----------------------------------------------------------------------+
 *  | Copyright (c) The PHP Group                                          |
 *  +----------------------------------------------------------------------+
 *  | This source file is subject to version 3.01 of the PHP license,      |
 *  | that is bundled with this package in the file LICENSE, and is        |
 *  | available through the world-wide-web at the following url:           |
 *  | https://www.php.net/license/3_01.txt                                 |
 *  | If you did not receive a copy of the PHP license and are unable to   |
 *  | obtain it through the world-wide-web, please send a note to          |
 *  | license@php.net so we can mail you a copy immediately.               |
 *  +----------------------------------------------------------------------+
 *  | Authors: Dmitry Stogov <dmitry@php.net>                              |
 *  +----------------------------------------------------------------------+
 */

static ir_ref jit_FFI_CDATA_PTR(zend_jit_ctx *jit, ir_ref obj_ref)
{
	return ir_LOAD_A(ir_ADD_OFFSET(obj_ref, offsetof(zend_ffi_cdata, ptr)));
}

/* Reuse an unboxed cdata->ptr for the same SSA value, and forward it to the next version of that value. */
static ir_ref zend_jit_ffi_unbox_ptr(zend_jit_ctx *jit, zend_jit_ffi_info *ffi_info, int use, int def, ir_ref obj_ref)
{
	ir_ref ptr;

	if (ffi_info && use >= 0 && ffi_info[use].data_ptr) {
		ptr = ffi_info[use].data_ptr;
	} else {
		ptr = jit_FFI_CDATA_PTR(jit, obj_ref);
		if (ffi_info && use >= 0) {
			ffi_info[use].data_ptr = ptr;
		}
	}
	if (ffi_info && def >= 0 && def != use) {
		ffi_info[def].data_ptr = ptr;
	}
	return ptr;
}

static ir_ref jit_FFI_CDATA_TYPE(zend_jit_ctx *jit, ir_ref obj_ref)
{
	return ir_LOAD_A(ir_ADD_OFFSET(obj_ref, offsetof(zend_ffi_cdata, type)));
}

static ir_ref jit_FFI_CTYPE_TYPE(zend_jit_ctx *jit, ir_ref obj_ref)
{
	return ir_LOAD_A(ir_ADD_OFFSET(obj_ref, offsetof(zend_ffi_ctype, type)));
}

static int zend_jit_ffi_symbols_guard(zend_jit_ctx       *jit,
                                      const zend_op      *opline,
                                      zend_ssa           *ssa,
                                      int                 use,
                                      int                 def,
                                      uint32_t            info,
                                      zend_jit_addr       addr,
                                      HashTable          *ffi_symbols,
                                      zend_jit_ffi_info  *ffi_info);

static ir_ref zend_jit_ffi_guard(zend_jit_ctx       *jit,
                                 const zend_op      *opline,
                                 zend_ssa           *ssa,
                                 int                 use,
                                 int                 def,
                                 uint32_t            info,
                                 zend_jit_addr       addr,
                                 zend_ffi_type      *ffi_type,
                                 zend_jit_ffi_info  *ffi_info);

static int zend_jit_ffi_type_guard(zend_jit_ctx *jit, const zend_op *opline, ir_ref obj_ref, zend_ffi_type *ffi_type);

static int zend_jit_ffi_write(zend_jit_ctx       *jit,
                              zend_ssa           *ssa,
                              zend_jit_ffi_info  *ffi_info,
                              zend_ffi_type      *ffi_type,
                              ir_ref              ptr,
                              uint32_t            val_info,
                              zend_jit_addr       val_addr,
                              zend_ffi_type      *val_ffi_type,
                              zend_jit_addr       res_addr,
                              int                 res_def);

static ir_ref zend_jit_calloc(zend_jit_ctx        *jit,
                              size_t               size,
                              bool                 persistent,
                              const zend_op       *opline,
                              const zend_op_array *op_array)
{
	ir_ref ref;

	if (persistent) {
		ref = ir_CALL_2(IR_ADDR, ir_CONST_FUNC(calloc), ir_CONST_LONG(1), ir_CONST_ADDR(size));
	} else {
#if ZEND_DEBUG
		ref = ir_CALL_6(IR_ADDR, ir_CONST_FC_FUNC(_ecalloc),
			ir_CONST_LONG(1),
			ir_CONST_ADDR(size),
			op_array->filename ? ir_CONST_ADDR(op_array->filename->val) : IR_NULL,
			ir_CONST_U32(opline ? opline->lineno : 0),
			IR_NULL,
			ir_CONST_U32(0));
#else
		ref = ir_CALL_2(IR_ADDR, ir_CONST_FC_FUNC(_ecalloc), ir_CONST_LONG(1), ir_CONST_ADDR(size));
#endif
	}
	return ref;
}

static int zend_jit_ffi_init_call_sym(zend_jit_ctx         *jit,
                                      const zend_op        *opline,
                                      const zend_op_array  *op_array,
                                      zend_ssa             *ssa,
                                      const zend_ssa_op    *ssa_op,
                                      uint32_t              op1_info,
                                      zend_jit_addr         op1_addr,
                                      zend_ffi_symbol      *sym,
                                      HashTable            *op1_ffi_symbols,
                                      zend_jit_ffi_info    *ffi_info,
                                      ir_ref               *ffi_func_ref)
{
	zend_ffi_type *type;

	ZEND_ASSERT(sym->kind == ZEND_FFI_SYM_FUNC);
	type = ZEND_FFI_TYPE(sym->type);
	ZEND_ASSERT(type->kind == ZEND_FFI_TYPE_FUNC);

	if (!zend_jit_ffi_symbols_guard(jit, opline, ssa, ssa_op->op1_use, -1, op1_info, op1_addr, op1_ffi_symbols, ffi_info)) {
		return 0;
	}

	if (type->func.abi == ZEND_FFI_ABI_FASTCALL) {
		*ffi_func_ref = ir_CONST_FC_FUNC(sym->addr);
	} else {
		*ffi_func_ref = ir_CONST_FUNC(sym->addr);
	}
	return 1;
}

static int zend_jit_ffi_init_call_obj(zend_jit_ctx         *jit,
                                      const zend_op        *opline,
                                      const zend_op_array  *op_array,
                                      zend_ssa             *ssa,
                                      const zend_ssa_op    *ssa_op,
                                      uint32_t              op1_info,
                                      zend_jit_addr         op1_addr,
                                      uint32_t              op2_info,
                                      zend_jit_addr         op2_addr,
                                      zend_ffi_type        *op2_ffi_type,
                                      zend_jit_ffi_info    *ffi_info,
                                      ir_ref               *ffi_func_ref)
{
	ir_ref obj_ref;
	zend_ffi_type *type;

	ZEND_ASSERT(op2_ffi_type->kind == ZEND_FFI_TYPE_POINTER);
	type = ZEND_FFI_TYPE(op2_ffi_type->pointer.type);
	ZEND_ASSERT(type->kind == ZEND_FFI_TYPE_FUNC);

	obj_ref = zend_jit_ffi_guard(jit, opline, ssa, ssa_op->op2_use, -1, op2_info, op2_addr, op2_ffi_type, ffi_info);
	if (!obj_ref) {
		return 0;
	}

	*ffi_func_ref = obj_ref;

	return 1;
}

static int zend_jit_ffi_push_mem_arg(zend_jit_ctx *jit, const zend_op *opline,
		zend_jit_trace_stack *stack, uint32_t index,
		uint32_t op1_info, zend_jit_addr op1_addr, zend_ffi_type *op1_ffi_type,
		bool allow_string, bool allow_long, bool allow_null)
{
	uint8_t arg_flags = 0;
	ir_ref ref;
	uint32_t info = op1_info & (MAY_BE_ANY|MAY_BE_UNDEF);

	if (op1_ffi_type && !allow_long) {
		if (op1_ffi_type->kind == ZEND_FFI_TYPE_POINTER) {
			arg_flags |= ZREG_FFI_PTR_LOAD;
		}
		if (opline->op1_type & (IS_VAR|IS_TMP_VAR)) {
			arg_flags |= ZREG_FFI_ZVAL_DTOR;
		}
		if (op1_info & MAY_BE_REF) {
			arg_flags |= ZREG_FFI_ZVAL_DEREF;
		}
		ref = jit_Z_PTR(jit, op1_addr);
		SET_STACK_TYPE(stack, index, IS_OBJECT, 0);
		SET_STACK_REF_EX(stack, index, ref, arg_flags);
		return 1;
	}
	if (allow_string && info == MAY_BE_STRING) {
		if (op1_info & MAY_BE_REF) {
			arg_flags |= ZREG_FFI_ZVAL_DEREF;
		}
		if (opline->op1_type & (IS_VAR|IS_TMP_VAR)) {
			arg_flags |= ZREG_FFI_ZVAL_DTOR;
		}
		ref = jit_Z_PTR(jit, op1_addr);
		SET_STACK_TYPE(stack, index, IS_STRING, 0);
		SET_STACK_REF_EX(stack, index, ref, arg_flags);
		return 1;
	}
	if (allow_null && info == MAY_BE_NULL) {
		SET_STACK_TYPE(stack, index, IS_LONG, 0);
		SET_STACK_REF_EX(stack, index, IR_NULL, 0);
		return 1;
	}
	if (allow_long && info == MAY_BE_LONG && !(op1_info & MAY_BE_REF)) {
		ref = jit_Z_LVAL(jit, op1_addr);
		SET_STACK_TYPE(stack, index, IS_LONG, 0);
		SET_STACK_REF_EX(stack, index, ref, 0);
		return 1;
	}
	return 0;
}

/* SEND_VAR gives the CV a new SSA number even when the value is unchanged.
 * The loop phi's back edge is that number, so it has to be defined. */
static void zend_jit_ffi_forward_send_def(zend_jit_ctx *jit, const zend_ssa_op *ssa_op,
		uint32_t op1_info, zend_jit_addr op1_addr)
{
	uint32_t info;

	if (!ssa_op || ssa_op->op1_def < 0 || ssa_op->op1_def == ssa_op->op1_use || !jit->ra) {
		return;
	}
	if (jit->ra[ssa_op->op1_def].ref != IR_NULL) {
		return;
	}
	info = op1_info & (MAY_BE_ANY|MAY_BE_UNDEF);
	if (info == MAY_BE_LONG) {
		zend_jit_def_reg(jit, ZEND_ADDR_REG(ssa_op->op1_def), jit_Z_LVAL(jit, op1_addr));
	} else if (info == MAY_BE_DOUBLE) {
		zend_jit_def_reg(jit, ZEND_ADDR_REG(ssa_op->op1_def), jit_Z_DVAL(jit, op1_addr));
	}
}

static bool zend_jit_ffi_is_cstr(const zend_ffi_type *type)
{
	const zend_ffi_type *element;

	if (!type) {
		return false;
	}
	type = ZEND_FFI_TYPE(type);
	if (type->kind == ZEND_FFI_TYPE_POINTER) {
		element = ZEND_FFI_TYPE(type->pointer.type);
	} else if (type->kind == ZEND_FFI_TYPE_ARRAY) {
		element = ZEND_FFI_TYPE(type->array.type);
	} else {
		return false;
	}
	return element && element->kind == ZEND_FFI_TYPE_CHAR;
}

/* The trace already recorded this C string. guard_type is set when the call still has to check it. */
static bool zend_jit_ffi_prove_cstr(const zend_ssa_op *ssa_op, zend_ffi_type *type,
		zend_jit_ffi_info *ffi_info, zend_ffi_type **guard_type)
{
	int use;

	*guard_type = NULL;
	if (!zend_jit_ffi_is_cstr(type) || !ssa_op || ssa_op->op1_use < 0) {
		return false;
	}
	use = ssa_op->op1_use;
	if (ffi_info && (ffi_info[use].info & FFI_UNBOXED)) {
		return false;
	}
	if (!(ffi_info && ffi_info[use].type == ZEND_FFI_TYPE(type)
			&& !(ffi_info[use].info & FFI_TYPE_GUARD))) {
		*guard_type = ZEND_FFI_TYPE(type);
	}
	return true;
}

static int zend_jit_ffi_send_val(zend_jit_ctx         *jit,
                                 const zend_op        *opline,
                                 const zend_op_array  *op_array,
                                 zend_ssa             *ssa,
                                 const zend_ssa_op    *ssa_op,
                                 uint32_t              op1_info,
                                 zend_jit_addr         op1_addr,
                                 zend_jit_addr         op1_def_addr,
                                 zend_class_entry     *op1_ce,
                                 zend_ffi_type        *op1_ffi_type,
                                 zend_jit_ffi_info    *ffi_info)
{
	zend_jit_trace_stack_frame *call = JIT_G(current_frame)->call;
	zend_jit_trace_stack *stack = call->stack;
	zend_ffi_type *type = (zend_ffi_type*)(void*)call->call_opline;
	ir_ref ref = IR_UNUSED;
	uint8_t arg_type = IS_UNDEF;
	uint8_t arg_flags = 0;

	if (TRACE_FRAME_FFI_FUNC(call)) {
		if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_ADDR
		 || TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_TYPEOF
		 || TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_IS_NULL
		 || TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_FREE) {
			ZEND_ASSERT(opline->op2.num == 1);
			/* Owned / non-persistent types are omitted from the trace.
			 * FFI::addr()/typeof()/free() only need the CData object.
			 * isNull() still needs a pointer type to load cdata->ptr. */
			if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_IS_NULL) {
				if (!op1_ffi_type || op1_ffi_type->kind != ZEND_FFI_TYPE_POINTER) {
					return 0;
				}
				arg_flags |= ZREG_FFI_PTR_LOAD;
			}

			if (opline->op1_type & (IS_VAR|IS_TMP_VAR)) {
				arg_flags |= ZREG_FFI_ZVAL_DTOR;
			}
			if (op1_info & MAY_BE_REF) {
				arg_flags |= ZREG_FFI_ZVAL_DEREF;
			}
			ref = jit_Z_PTR(jit, op1_addr);
			SET_STACK_TYPE(stack, 0, IS_OBJECT, 0);
			SET_STACK_REF_EX(stack, 0, ref, arg_flags);
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_ALIGNOF
				|| TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_SIZEOF) {
			ZEND_ASSERT(opline->op2.num == 1);

			if (opline->op1_type & (IS_VAR|IS_TMP_VAR)) {
				arg_flags |= ZREG_FFI_ZVAL_DTOR;
			}
			if (op1_info & MAY_BE_REF) {
				arg_flags |= ZREG_FFI_ZVAL_DEREF;
			}
			if (op1_ce == zend_ffi_api->ctype_ce) {
				arg_flags |= ZREG_FFI_CTYPE;
			}
			ref = jit_Z_PTR(jit, op1_addr);
			SET_STACK_TYPE(stack, 0, IS_OBJECT, 0);
			SET_STACK_REF_EX(stack, 0, ref, arg_flags);
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_NEW) {
			if (opline->op2.num == 1) {
				if (op1_ffi_type && (opline->op1_type & (IS_VAR|IS_TMP_VAR))) {
					arg_flags |= ZREG_FFI_ZVAL_DTOR;
					if (op1_info & MAY_BE_REF) {
						arg_flags |= ZREG_FFI_ZVAL_DEREF;
					}
					ref = jit_Z_PTR(jit, op1_addr);
					SET_STACK_TYPE(stack, 0, IS_OBJECT, 0);
					SET_STACK_REF_EX(stack, 0, ref, arg_flags);
				}
			} else if (opline->op2.num == 2) {
				ZEND_ASSERT(opline->op1_type == IS_CONST);
				SET_STACK_TYPE(stack, 1, zend_is_true(RT_CONSTANT(opline, opline->op1)) ? IS_TRUE : IS_FALSE, 0);
			} else {
				ZEND_ASSERT(opline->op2.num == 3);
				ZEND_ASSERT(opline->op1_type == IS_CONST);
				SET_STACK_TYPE(stack, 2, zend_is_true(RT_CONSTANT(opline, opline->op1)) ? IS_TRUE : IS_FALSE, 0);
			}
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_CAST) {
			if (opline->op2.num == 1) {
				if (op1_ffi_type && (opline->op1_type & (IS_VAR|IS_TMP_VAR))) {
					arg_flags |= ZREG_FFI_ZVAL_DTOR;
					if (op1_info & MAY_BE_REF) {
						arg_flags |= ZREG_FFI_ZVAL_DEREF;
					}
					ref = jit_Z_PTR(jit, op1_addr);
					SET_STACK_TYPE(stack, 0, IS_OBJECT, 0);
					SET_STACK_REF_EX(stack, 0, ref, arg_flags);
				}
			} else {
				ZEND_ASSERT(opline->op2.num == 2);

				/* Call FFI::cast() right here and pass result */
				if (op1_ffi_type) {

					ref = jit_Z_PTR(jit, op1_addr);
					if (op1_info & MAY_BE_REF) {
						ir_ref if_ref = ir_IF(ir_EQ(jit_Z_TYPE(jit, op1_addr), ir_CONST_U8(IS_REFERENCE)));
						ir_IF_TRUE(if_ref);
						ir_ref ref2 = jit_Z_PTR_ref(jit, ir_ADD_OFFSET(ref, offsetof(zend_reference, val)));
						ir_MERGE_WITH_EMPTY_FALSE(if_ref);
						ref = ir_PHI_2(IR_ADDR, ref2, ref);
					}

					if (op1_ffi_type->kind == ZEND_FFI_TYPE_POINTER
					 && type->kind != ZEND_FFI_TYPE_POINTER
					 && ZEND_FFI_TYPE(op1_ffi_type->pointer.type)->kind == ZEND_FFI_TYPE_VOID) {
						/* automatically dereference void* pointers ??? */
						// JIT: cdata->ptr = *(void**)arg->ptr
						ref = ir_LOAD_A(jit_FFI_CDATA_PTR(jit, ref));
						ref = ir_CALL_2(IR_ADDR, ir_CONST_FUNC(zend_ffi_api->cdata_create), ref, ir_CONST_ADDR(type));
					} else if (op1_ffi_type->kind == ZEND_FFI_TYPE_ARRAY
					 && type->kind == ZEND_FFI_TYPE_POINTER
					 && zend_ffi_api->is_compatible_type(ZEND_FFI_TYPE(op1_ffi_type->array.type), ZEND_FFI_TYPE(type->pointer.type))) {
						ref = ir_CALL_2(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_ffi_create_ptr),
							ir_CONST_ADDR(type), jit_FFI_CDATA_PTR(jit, ref));
						SET_STACK_TYPE(stack, 1, IS_OBJECT, 0);
						SET_STACK_REF_EX(stack, 1, ref, 0);
					} else if (op1_ffi_type->kind == ZEND_FFI_TYPE_POINTER
					 && type->kind == ZEND_FFI_TYPE_ARRAY
					 && zend_ffi_api->is_compatible_type(ZEND_FFI_TYPE(op1_ffi_type->pointer.type), ZEND_FFI_TYPE(type->array.type))) {
						// JIT: cdata->ptr = *arg->ptr;
						ref = ir_LOAD_A(jit_FFI_CDATA_PTR(jit, ref));
						ref = ir_CALL_2(IR_ADDR, ir_CONST_FUNC(zend_ffi_api->cdata_create), ref, ir_CONST_ADDR(type));
					} else if (type->size > op1_ffi_type->size) {
						ZEND_ASSERT(type->size <= op1_ffi_type->size);
					} else {
						// TODO: holder usage ???
						ref = jit_FFI_CDATA_PTR(jit, ref);
						ref = ir_CALL_2(IR_ADDR, ir_CONST_FUNC(zend_ffi_api->cdata_create), ref, ir_CONST_ADDR(type));
					}
					SET_STACK_TYPE(stack, 1, IS_OBJECT, 0);
					SET_STACK_REF_EX(stack, 1, ref, 0);
					if (opline->op1_type & (IS_VAR|IS_TMP_VAR)) {
						/* release argument and transfer ownweship */
						ir_ref src = jit_Z_PTR(jit, op1_addr);

						// JIT: if (!GC_DELREF(src))
						ir_ref if_not_zero = ir_IF(jit_GC_DELREF(jit, src));
						ir_IF_FALSE(if_not_zero);

						// JIT: if (Z_TYPE_P(arg) == IS_REFERENCE)
						ir_ref if_ref = ir_IF(ir_EQ(jit_Z_TYPE(jit, op1_addr), ir_CONST_U8(IS_REFERENCE)));
						ir_IF_TRUE(if_ref);

						// JIT: arg = Z_PTR(Z_REFVAL_P(arg));
						ir_ref src_obj = jit_Z_PTR_ref(jit, ir_ADD_OFFSET(src, offsetof(zend_reference, val)));

						// JIT: if (GC_REFCOUNT(arg_obj) == 1)
						ir_ref if_one = ir_IF(ir_EQ(jit_GC_REFCOUNT(jit, src_obj), ir_CONST_U32(1)));
						ir_IF_TRUE(if_one);
						ir_MERGE_WITH_EMPTY_FALSE(if_ref);
						src_obj = ir_PHI_2(IR_ADDR, src_obj, src);

						// JIT: if (old_cdata->flags & ZEND_FFI_FLAG_OWNED)
						ir_ref a = ir_ADD_OFFSET(src_obj, offsetof(zend_ffi_cdata, flags));
						ir_ref f = ir_LOAD_U32(a);
						ir_ref if_owned = ir_IF(ir_AND_U32(f, ir_CONST_U32(ZEND_FFI_FLAG_OWNED)));
						ir_IF_TRUE(if_owned);

						/* transfer ownership */
						// JIT: old_cdata->flags &= ~ZEND_FFI_FLAG_OWNED;
						ir_STORE(a, ir_AND_U32(f, ir_CONST_U32(~ZEND_FFI_FLAG_OWNED)));
						// JIT: cdata->flags |= ZEND_FFI_FLAG_OWNED;
						a = ir_ADD_OFFSET(ref, offsetof(zend_ffi_cdata, flags));
						ir_STORE(a, ir_OR_U32(ir_LOAD_U32(a), ir_CONST_U32(ZEND_FFI_FLAG_OWNED)));

						ir_MERGE_WITH_EMPTY_FALSE(if_owned);
						ir_MERGE_WITH_EMPTY_FALSE(if_one);

						/* release */
						jit_ZVAL_DTOR(jit, src, op1_info, opline);
						ir_MERGE_WITH_EMPTY_TRUE(if_not_zero);
					}
				} else if (type->kind < ZEND_FFI_TYPE_POINTER) {
					/* numeric conversion */
					ref = zend_jit_calloc(jit, type->size, 0, opline, op_array);
					if (!zend_jit_ffi_write(jit, NULL, NULL, type, ref, op1_info, op1_addr, op1_ffi_type, 0, -1)) {
						return 0;
					}
					ref = ir_CALL_2(IR_ADDR, ir_CONST_FUNC(zend_ffi_api->cdata_create), ref, ir_CONST_ADDR(type));
					ir_STORE(ir_ADD_OFFSET(ref, offsetof(zend_ffi_cdata, flags)), ir_CONST_U32(ZEND_FFI_FLAG_OWNED));
					SET_STACK_TYPE(stack, 1, IS_OBJECT, 0);
					SET_STACK_REF_EX(stack, 1, ref, 0);
				} else if (type->kind == ZEND_FFI_TYPE_POINTER) {
					if ((op1_info & (MAY_BE_REF|MAY_BE_ANY|MAY_BE_UNDEF)) == MAY_BE_NULL) {
						ref = ir_CALL_2(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_ffi_create_ptr),
							ir_CONST_ADDR(type), IR_NULL);
						SET_STACK_TYPE(stack, 1, IS_OBJECT, 0);
						SET_STACK_REF_EX(stack, 1, ref, 0);
					} else if ((op1_info & (MAY_BE_REF|MAY_BE_ANY|MAY_BE_UNDEF)) == MAY_BE_LONG) {
						ref = ir_CALL_2(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_ffi_create_ptr),
							ir_CONST_ADDR(type), jit_Z_LVAL(jit, op1_addr));
						SET_STACK_TYPE(stack, 1, IS_OBJECT, 0);
						SET_STACK_REF_EX(stack, 1, ref, 0);
					} else {
						/* Mixed SSA type (e.g. long|object); leave it to the VM. */
						return 0;
					}
				} else {
					return 0;
				}
			}
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_TYPE) {
			ZEND_ASSERT(opline->op2.num == 1);
			if (op1_ffi_type && (opline->op1_type & (IS_VAR|IS_TMP_VAR))) {
				arg_flags |= ZREG_FFI_ZVAL_DTOR;
				if (op1_info & MAY_BE_REF) {
					arg_flags |= ZREG_FFI_ZVAL_DEREF;
				}
				ref = jit_Z_PTR(jit, op1_addr);
				SET_STACK_TYPE(stack, 0, IS_OBJECT, 0);
				SET_STACK_REF_EX(stack, 0, ref, arg_flags);
			}
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_MEMCPY
				|| TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_MEMCMP
				|| TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_MEMSET
				|| TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_STRING) {
			uint32_t n = opline->op2.num;
			uint32_t which = TRACE_FRAME_FFI_FUNC(call);
			bool allow_string = false;
			bool allow_long = false;
			bool allow_null = false;

			if (n < 1 || n > 3) {
				return 0;
			}
			if (which == TRACE_FRAME_FFI_FUNC_MEMCPY) {
				allow_string = (n == 2);
				allow_long = (n == 3);
			} else if (which == TRACE_FRAME_FFI_FUNC_MEMCMP) {
				allow_string = (n == 1 || n == 2);
				allow_long = (n == 3);
			} else if (which == TRACE_FRAME_FFI_FUNC_MEMSET) {
				allow_long = (n == 2 || n == 3);
			} else if (n == 2) {
				allow_long = true;
				allow_null = true;
			} else if (n != 1) {
				return 0;
			}
			if (!zend_jit_ffi_push_mem_arg(jit, opline, stack, n - 1,
					op1_info, op1_addr, op1_ffi_type, allow_string, allow_long, allow_null)) {
				return 0;
			}
			if (which == TRACE_FRAME_FFI_FUNC_STRING && n == 1) {
				zend_ffi_type *guard_type = NULL;

				if (zend_jit_ffi_prove_cstr(ssa_op, op1_ffi_type, ffi_info, &guard_type)) {
					stack[n - 1].flags |= ZREG_FFI_CSTR;
					call->ffi_cstr_type = guard_type;
				}
			}
		} else {
			ZEND_UNREACHABLE();
		}
		zend_jit_ffi_forward_send_def(jit, ssa_op, op1_info, op1_addr);
		return 1;
	}
	ZEND_ASSERT(type->kind == ZEND_FFI_TYPE_FUNC);
	if (type->attr & ZEND_FFI_ATTR_VARIADIC) {
		ZEND_ASSERT(TRACE_FRAME_NUM_ARGS(call) >= zend_hash_num_elements(type->func.args));
	} else {
		ZEND_ASSERT(TRACE_FRAME_NUM_ARGS(call) == zend_hash_num_elements(type->func.args));
	}
	ZEND_ASSERT(opline->op2.num > 0 && opline->op2.num <= TRACE_FRAME_NUM_ARGS(call));

	if (op1_info & MAY_BE_REF) {
		op1_addr = jit_ZVAL_DEREF(jit, op1_addr);
		op1_info &= ~MAY_BE_REF;
		if (opline->op1_type & (IS_VAR|IS_TMP_VAR)) {
			// TODO: dtor ???
		}
	}

	if (opline->op2.num - 1 < zend_hash_num_elements(type->func.args)) {
		type = zend_hash_index_find_ptr(type->func.args, opline->op2.num - 1);
		type = ZEND_FFI_TYPE(type);
		zend_ffi_type_kind type_kind = type->kind;

		if (type_kind == ZEND_FFI_TYPE_ENUM) {
			type_kind = type->enumeration.kind;
		}
		switch (type_kind) {
			case ZEND_FFI_TYPE_FLOAT:
				if (op1_info == MAY_BE_LONG) {
					ref = ir_INT2F((jit_Z_LVAL(jit, op1_addr)));
				} else if (op1_info == MAY_BE_DOUBLE) {
					ref = ir_D2F(jit_Z_DVAL(jit, op1_addr));
				} else {
					ZEND_UNREACHABLE();
				}
				break;
			case ZEND_FFI_TYPE_DOUBLE:
				if (op1_info == MAY_BE_LONG) {
					ref = ir_INT2D((jit_Z_LVAL(jit, op1_addr)));
				} else if (op1_info == MAY_BE_DOUBLE) {
					ref = jit_Z_DVAL(jit, op1_addr);
				} else {
					ZEND_UNREACHABLE();
				}
				break;
			case ZEND_FFI_TYPE_UINT8:
				if (op1_info == MAY_BE_LONG) {
					ref = ir_TRUNC_U8(jit_Z_LVAL(jit, op1_addr));
				} else {
					ZEND_UNREACHABLE();
				}
				break;
			case ZEND_FFI_TYPE_SINT8:
				if (op1_info == MAY_BE_LONG) {
					ref = ir_TRUNC_I8(jit_Z_LVAL(jit, op1_addr));
				} else {
					ZEND_UNREACHABLE();
				}
				break;
			case ZEND_FFI_TYPE_UINT16:
				if (op1_info == MAY_BE_LONG) {
					ref = ir_TRUNC_U16(jit_Z_LVAL(jit, op1_addr));
				} else {
					ZEND_UNREACHABLE();
				}
				break;
			case ZEND_FFI_TYPE_SINT16:
				if (op1_info == MAY_BE_LONG) {
					ref = ir_TRUNC_I16(jit_Z_LVAL(jit, op1_addr));
				} else {
					ZEND_UNREACHABLE();
				}
				break;
#ifdef ZEND_ENABLE_ZVAL_LONG64
			case ZEND_FFI_TYPE_UINT32:
				if (op1_info == MAY_BE_LONG) {
					ref = ir_TRUNC_U32(jit_Z_LVAL(jit, op1_addr));
				} else {
					ZEND_UNREACHABLE();
				}
				break;
			case ZEND_FFI_TYPE_SINT32:
				if (op1_info == MAY_BE_LONG) {
					ref = ir_TRUNC_I32(jit_Z_LVAL(jit, op1_addr));
				} else {
					ZEND_UNREACHABLE();
				}
				break;
			case ZEND_FFI_TYPE_UINT64:
			case ZEND_FFI_TYPE_SINT64:
				if (op1_info == MAY_BE_LONG) {
					ref = jit_Z_LVAL(jit, op1_addr);
				} else {
					ZEND_UNREACHABLE();
				}
				break;
#else
			case ZEND_FFI_TYPE_UINT32:
			case ZEND_FFI_TYPE_SINT32:
				if (op1_info == MAY_BE_LONG) {
					ref = jit_Z_LVAL(jit, op1_addr);
				} else {
					ZEND_UNREACHABLE();
				}
				break;
#endif
			case ZEND_FFI_TYPE_BOOL:
				if (op1_info == MAY_BE_NULL || op1_info == MAY_BE_FALSE) {
					ref = IR_FALSE;
				} else if (op1_info == MAY_BE_TRUE) {
					ref = IR_TRUE;
				} else if (op1_info == (MAY_BE_FALSE|MAY_BE_TRUE)) {
					ref = ir_SUB_U8(jit_Z_TYPE(jit, op1_addr), ir_CONST_U8(IS_FALSE));
				} else if (op1_info == MAY_BE_LONG) {
					ref = ir_NE(jit_Z_LVAL(jit, op1_addr), ir_CONST_LONG(0));
				} else if (op1_info == MAY_BE_DOUBLE) {
					ref = ir_NE(jit_Z_DVAL(jit, op1_addr), ir_CONST_DOUBLE(0.0));
				} else {
					ZEND_UNREACHABLE();
				}
				break;
			case ZEND_FFI_TYPE_CHAR:
				if (op1_info == MAY_BE_LONG) {
					ref = ir_TRUNC_C(jit_Z_LVAL(jit, op1_addr));
				} else {
					ZEND_UNREACHABLE();
				}
				break;
			case ZEND_FFI_TYPE_POINTER:
				if ((op1_info & (MAY_BE_ANY|MAY_BE_UNDEF)) == MAY_BE_STRING
				 && ZEND_FFI_TYPE(type->pointer.type)->kind == ZEND_FFI_TYPE_CHAR) {
					arg_type = IS_STRING;
					ref = jit_Z_PTR(jit, op1_addr);
					if (opline->op1_type & (IS_VAR|IS_TMP_VAR)) {
						arg_flags |= ZREG_FFI_ZVAL_DTOR;
					}
				} else if ((op1_info & (MAY_BE_ANY|MAY_BE_UNDEF)) == MAY_BE_NULL) {
					arg_type = IS_NULL;
					ref = IR_NULL;
				} else if (op1_ffi_type
				 && op1_ffi_type->kind == ZEND_FFI_TYPE_POINTER
				 && (ZEND_FFI_TYPE(type->pointer.type) == ZEND_FFI_TYPE(op1_ffi_type->pointer.type)
				  || zend_ffi_api->is_compatible_type(ZEND_FFI_TYPE(op1_ffi_type->pointer.type), ZEND_FFI_TYPE(type->pointer.type)))) {
					// TODO: guards ???
					arg_type = IS_OBJECT;
					ref = jit_Z_PTR(jit, op1_addr);
					arg_flags |= ZREG_FFI_PTR_LOAD;
					if (opline->op1_type & (IS_VAR|IS_TMP_VAR)) {
						arg_flags |= ZREG_FFI_ZVAL_DTOR;
					}
				} else if (op1_ffi_type
				 && op1_ffi_type->kind == ZEND_FFI_TYPE_ARRAY
				 && (ZEND_FFI_TYPE(type->pointer.type) == ZEND_FFI_TYPE(op1_ffi_type->array.type)
				  || zend_ffi_api->is_compatible_type(ZEND_FFI_TYPE(op1_ffi_type->array.type), ZEND_FFI_TYPE(type->pointer.type)))) {
					// TODO: guards ???
					arg_type = IS_OBJECT;
					ref = jit_Z_PTR(jit, op1_addr);
					if (opline->op1_type & (IS_VAR|IS_TMP_VAR)) {
						arg_flags |= ZREG_FFI_ZVAL_DTOR;
					}
				} else {
					/* Distinct cdef types can describe the same C type. Let the VM call handle it. */
					return 0;
				}
				break;
			default:
				return 0;
		}
	} else {
		if (op1_info == MAY_BE_NULL) {
			ref = IR_NULL;
		} else if (op1_info == MAY_BE_FALSE) {
			ref = IR_FALSE;
		} else if (op1_info == MAY_BE_TRUE) {
			ref = IR_TRUE;
		} else if (op1_info == (MAY_BE_FALSE|MAY_BE_TRUE)) {
			ref = ir_SUB_U8(jit_Z_TYPE(jit, op1_addr), ir_CONST_U8(IS_FALSE));
		} else if (op1_info == MAY_BE_LONG) {
			ref = jit_Z_LVAL(jit, op1_addr);
		} else if (op1_info == MAY_BE_DOUBLE) {
			ref = jit_Z_DVAL(jit, op1_addr);
		} else if ((op1_info & (MAY_BE_ANY|MAY_BE_UNDEF)) == MAY_BE_STRING) {
			arg_type = IS_STRING;
			ref = jit_Z_PTR(jit, op1_addr);
			if (opline->op1_type & (IS_VAR|IS_TMP_VAR)) {
				arg_flags |= ZREG_FFI_ZVAL_DTOR;
			}
		} else {
			ZEND_UNREACHABLE();
		}
	}

	SET_STACK_TYPE(stack, opline->op2.num - 1, arg_type, 0);
	SET_STACK_REF_EX(stack, opline->op2.num - 1, ref, arg_flags);
	zend_jit_ffi_forward_send_def(jit, ssa_op, op1_info, op1_addr);

	return 1;
}

static ir_ref zend_jit_gc_deref(zend_jit_ctx *jit, ir_ref ref)
{
	ir_ref if_ref, ref2;

	if_ref = ir_IF(ir_EQ(
		ir_AND_U32(
			ir_LOAD_U32(ir_ADD_OFFSET(ref, offsetof(zend_refcounted_h, u.type_info))),
			ir_CONST_U32(GC_TYPE_MASK)),
		ir_CONST_U32(IS_REFERENCE)));
	ir_IF_TRUE(if_ref);
	ref2 = jit_Z_PTR_ref(jit, ir_ADD_OFFSET(ref, offsetof(zend_reference, val)));
	ir_MERGE_WITH_EMPTY_FALSE(if_ref);
	return ir_PHI_2(IR_ADDR, ref2, ref);
}

static ir_ref zend_jit_ffi_raw_arg(zend_jit_ctx *jit, zend_jit_trace_stack *stack, uint32_t index)
{
	ir_ref ref = STACK_REF(stack, index);

	if (STACK_FLAGS(stack, index) & ZREG_FFI_ZVAL_DEREF) {
		ref = zend_jit_gc_deref(jit, ref);
	}
	return ref;
}

static ir_ref zend_jit_ffi_type_addr(zend_jit_ctx *jit, ir_ref cdata)
{
	return ir_AND_A(jit_FFI_CDATA_TYPE(jit, cdata), ir_CONST_ADDR(~(uintptr_t)ZEND_FFI_TYPE_OWNED));
}

static void zend_jit_ffi_exit_on_failure(zend_jit_ctx *jit, const zend_op *opline, ir_ref ok,
		zend_jit_addr res_addr)
{
	ir_ref if_ok = ir_IF(ir_NE(ok, ir_CONST_I32(0)));

	ir_IF_FALSE_cold(if_ok);
	if (res_addr) {
		/* Drop a leftover temporary without freeing it. It may alias the
		 * value already stored in a CV by the previous iteration. */
		jit_set_Z_TYPE_INFO(jit, res_addr, IS_UNDEF);
	}
	jit_SET_EX_OPLINE(jit, opline);
	ir_IJMP(jit_STUB_ADDR(jit, jit_stub_exception_handler));
	ir_IF_TRUE(if_ok);
}

static ir_ref zend_jit_ffi_limit(zend_jit_ctx *jit, zend_jit_trace_stack *stack, uint32_t index, ir_ref raw)
{
	if (STACK_FLAGS(stack, index) & ZREG_FFI_PTR_LOAD) {
		return ir_CONST_LONG(-1);
	}
	if (STACK_TYPE(stack, index) == IS_STRING) {
		return ir_LOAD_L(ir_ADD_OFFSET(raw, offsetof(zend_string, len)));
	}
	return ir_LOAD_L(ir_ADD_OFFSET(zend_jit_ffi_type_addr(jit, raw), offsetof(zend_ffi_type, size)));
}

static ir_ref zend_jit_ffi_mem_ptr(zend_jit_ctx *jit, zend_jit_trace_stack *stack, uint32_t index, ir_ref raw)
{
	ir_ref ptr;

	if (STACK_TYPE(stack, index) == IS_STRING) {
		return ir_ADD_OFFSET(raw, offsetof(zend_string, val));
	}
	ptr = jit_FFI_CDATA_PTR(jit, raw);
	if (STACK_FLAGS(stack, index) & ZREG_FFI_PTR_LOAD) {
		ptr = ir_LOAD_A(ptr);
	}
	return ptr;
}

/* A constant copy of this size is a few integer moves. Larger copies stay in the helper. */
#define ZEND_JIT_FFI_MEM_INLINE 16

static bool zend_jit_ffi_const_long(zend_jit_ctx *jit, ir_ref ref, zend_long *out)
{
	const ir_insn *insn;

	if (!IR_IS_CONST_REF(ref)) {
		return false;
	}
	insn = &jit->ctx.ir_base[ref];
	if (insn->type != IR_LONG) {
		return false;
	}
	*out = (zend_long) insn->val.i64;
	return true;
}

/* BOUND_OK needs no check, BOUND_FAIL is already out of range, BOUND_CHECK compares at runtime. */
#define ZEND_JIT_FFI_BOUND_OK    0
#define ZEND_JIT_FFI_BOUND_FAIL  1
#define ZEND_JIT_FFI_BOUND_CHECK 2

static int zend_jit_ffi_bound_kind(zend_jit_ctx *jit, zend_long size, ir_ref limit)
{
	zend_long bound;

	if (!zend_jit_ffi_const_long(jit, limit, &bound)) {
		return ZEND_JIT_FFI_BOUND_CHECK;
	}
	if ((size_t) bound == SIZE_MAX || (size_t) size <= (size_t) bound) {
		return ZEND_JIT_FFI_BOUND_OK;
	}
	return ZEND_JIT_FFI_BOUND_FAIL;
}

static uint32_t zend_jit_ffi_mem_chunk(uint32_t left)
{
	if (left >= 8) {
		return 8;
	}
	if (left >= 4) {
		return 4;
	}
	if (left >= 2) {
		return 2;
	}
	return 1;
}

static ir_ref zend_jit_ffi_load_chunk(zend_jit_ctx *jit, ir_ref addr, uint32_t chunk)
{
	if (chunk == 8) {
		return ir_LOAD_U64(addr);
	}
	if (chunk == 4) {
		return ir_LOAD_U32(addr);
	}
	if (chunk == 2) {
		return ir_LOAD_U16(addr);
	}
	return ir_LOAD_U8(addr);
}

static ir_ref zend_jit_ffi_fill_chunk(zend_jit_ctx *jit, ir_ref pattern, uint32_t chunk)
{
	if (chunk == 8) {
		return pattern;
	}
	if (chunk == 4) {
		return ir_TRUNC_U32(pattern);
	}
	if (chunk == 2) {
		return ir_TRUNC_U16(pattern);
	}
	return ir_TRUNC_U8(pattern);
}

/* Every byte is loaded before the first store, so a short overlapping copy stays intact. */
static void zend_jit_ffi_copy_bytes(zend_jit_ctx *jit, ir_ref dst, ir_ref src, uint32_t size)
{
	ir_ref val[4];
	uint32_t off[4];
	uint32_t n = 0, pos = 0;

	while (pos < size) {
		uint32_t chunk = zend_jit_ffi_mem_chunk(size - pos);

		off[n] = pos;
		val[n] = zend_jit_ffi_load_chunk(jit, ir_ADD_OFFSET(src, pos), chunk);
		n++;
		pos += chunk;
	}
	for (pos = 0; pos < n; pos++) {
		ir_STORE(ir_ADD_OFFSET(dst, off[pos]), val[pos]);
	}
}

static void zend_jit_ffi_set_bytes(zend_jit_ctx *jit, ir_ref dst, ir_ref ch, uint32_t size)
{
	ir_ref pattern;
	zend_long byte;
	uint32_t pos = 0;

	if (zend_jit_ffi_const_long(jit, ch, &byte)) {
		uint64_t b = (uint8_t) byte;

		pattern = ir_CONST_U64(b * 0x0101010101010101ULL);
	} else {
		pattern = ir_MUL_U64(ir_ZEXT_U64(ir_TRUNC_U8(ch)), ir_CONST_U64(0x0101010101010101ULL));
	}
	while (pos < size) {
		uint32_t chunk = zend_jit_ffi_mem_chunk(size - pos);

		ir_STORE(ir_ADD_OFFSET(dst, pos), zend_jit_ffi_fill_chunk(jit, pattern, chunk));
		pos += chunk;
	}
}

/* True when the copy was emitted. A false result leaves the helper to do the work. */
static bool zend_jit_ffi_mem_inline(zend_jit_ctx *jit, const zend_op *opline,
		zend_jit_trace_stack *stack, uint32_t func, zend_long size,
		ir_ref raw0, ir_ref ptr0, zend_jit_addr res_addr)
{
	ir_ref limit0, limit1 = IR_UNUSED, ptr1 = IR_UNUSED;
	int kind0, kind1 = ZEND_JIT_FFI_BOUND_OK;
	int32_t exit_point;
	const void *exit_addr;

	if (size < 0 || size > ZEND_JIT_FFI_MEM_INLINE) {
		return false;
	}
	if (size == 0) {
		if (res_addr) {
			jit_set_Z_TYPE_INFO(jit, res_addr, IS_NULL);
		}
		return true;
	}
	limit0 = zend_jit_ffi_limit(jit, stack, 0, raw0);
	kind0 = zend_jit_ffi_bound_kind(jit, size, limit0);
	if (func == TRACE_FRAME_FFI_FUNC_MEMCPY) {
		ir_ref raw1 = zend_jit_ffi_raw_arg(jit, stack, 1);

		ptr1 = zend_jit_ffi_mem_ptr(jit, stack, 1, raw1);
		limit1 = zend_jit_ffi_limit(jit, stack, 1, raw1);
		kind1 = zend_jit_ffi_bound_kind(jit, size, limit1);
	}
	if (kind0 == ZEND_JIT_FFI_BOUND_FAIL || kind1 == ZEND_JIT_FFI_BOUND_FAIL) {
		return false;
	}
	if (kind0 == ZEND_JIT_FFI_BOUND_CHECK || kind1 == ZEND_JIT_FFI_BOUND_CHECK) {
		exit_point = zend_jit_trace_get_exit_point(opline, 0);
		exit_addr = zend_jit_trace_get_exit_addr(exit_point);
		if (!exit_addr) {
			return false;
		}
		if (kind0 == ZEND_JIT_FFI_BOUND_CHECK) {
			ir_GUARD(ir_ULE(ir_CONST_LONG(size), limit0), ir_CONST_ADDR(exit_addr));
		}
		if (kind1 == ZEND_JIT_FFI_BOUND_CHECK) {
			ir_GUARD(ir_ULE(ir_CONST_LONG(size), limit1), ir_CONST_ADDR(exit_addr));
		}
	}
	if (size != 0) {
		if (func == TRACE_FRAME_FFI_FUNC_MEMSET) {
			zend_jit_ffi_set_bytes(jit, ptr0, STACK_REF(stack, 1), (uint32_t) size);
		} else {
			zend_jit_ffi_copy_bytes(jit, ptr0, ptr1, (uint32_t) size);
		}
	}
	if (res_addr) {
		jit_set_Z_TYPE_INFO(jit, res_addr, IS_NULL);
	}
	return true;
}

/* No CData kind check: the argument was already proven to be a char pointer or a char array. */
static void zend_jit_ffi_string_inline(zend_jit_ctx *jit, const zend_op *opline,
		zend_jit_addr res_addr, ir_ref ptr)
{
	ir_ref if_ptr, end_str, len;

	if (!res_addr) {
		return;
	}
	jit_SET_EX_OPLINE(jit, opline);
	if_ptr = ir_IF(ir_NE(ptr, IR_NULL));
	ir_IF_TRUE(if_ptr);
	len = ir_CALL_1(IR_LONG, ir_CONST_FC_FUNC(zend_jit_ffi_cstr_len), ptr);
	ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_ffi_zval_string_init),
		jit_ZVAL_ADDR(jit, res_addr), ptr, len);
	end_str = ir_END();
	ir_IF_FALSE(if_ptr);
	jit_set_Z_TYPE_INFO(jit, res_addr, IS_NULL);
	ir_MERGE_2(end_str, ir_END());
}

static void zend_jit_ffi_guard_cstr(zend_jit_ctx *jit, const zend_op *opline, ir_ref raw,
		zend_jit_addr res_addr)
{
	ir_ref ok;

	if (!res_addr) {
		return;
	}
	jit_SET_EX_OPLINE(jit, opline);
	ok = ir_CALL_2(IR_I32, ir_CONST_FC_FUNC(zend_jit_ffi_string_cstr),
		jit_ZVAL_ADDR(jit, res_addr), raw);
	zend_jit_ffi_exit_on_failure(jit, opline, ok, res_addr);
}

static int zend_jit_ffi_mem_op(zend_jit_ctx *jit, const zend_op *opline,
		zend_jit_trace_stack_frame *call, zend_jit_addr res_addr)
{
	zend_jit_trace_stack *stack = call->stack;
	uint32_t func = TRACE_FRAME_FFI_FUNC(call);
	uint32_t num_args = TRACE_FRAME_NUM_ARGS(call);
	ir_ref raw0, size, ptr0, ok;
	bool with_size;

	if (num_args < 1) {
		return 0;
	}
	if (STACK_TYPE(stack, 0) != IS_OBJECT
	 && !(func == TRACE_FRAME_FFI_FUNC_MEMCMP && STACK_TYPE(stack, 0) == IS_STRING)) {
		return 0;
	}
	with_size = func == TRACE_FRAME_FFI_FUNC_STRING && num_args > 1 && STACK_REF(stack, 1) != IR_NULL;
	if (func == TRACE_FRAME_FFI_FUNC_STRING) {
		if (with_size && STACK_TYPE(stack, 1) != IS_LONG) {
			return 0;
		}
	} else if (num_args < 3 || STACK_TYPE(stack, 2) != IS_LONG
			|| (func != TRACE_FRAME_FFI_FUNC_MEMSET
				&& STACK_TYPE(stack, 1) != IS_OBJECT
				&& STACK_TYPE(stack, 1) != IS_STRING)
			|| (func == TRACE_FRAME_FFI_FUNC_MEMSET && STACK_TYPE(stack, 1) != IS_LONG)) {
		return 0;
	}

	raw0 = zend_jit_ffi_raw_arg(jit, stack, 0);
	if (func == TRACE_FRAME_FFI_FUNC_STRING) {
		if (with_size) {
			size = STACK_REF(stack, 1);
			ptr0 = zend_jit_ffi_mem_ptr(jit, stack, 0, raw0);
			if (res_addr) {
				jit_SET_EX_OPLINE(jit, opline);
				ok = ir_CALL_4(IR_I32, ir_CONST_FC_FUNC(zend_jit_ffi_do_stringl),
					jit_ZVAL_ADDR(jit, res_addr), ptr0, size,
					zend_jit_ffi_limit(jit, stack, 0, raw0));
				zend_jit_ffi_exit_on_failure(jit, opline, ok, res_addr);
			}
		} else if (STACK_FLAGS(stack, 0) & ZREG_FFI_CSTR) {
			zend_ffi_type *expect = call->ffi_cstr_type;
			ir_ref ptr = zend_jit_ffi_mem_ptr(jit, stack, 0, raw0);

			/* A different CData stays in the helper, which still throws the real error. */
			if (expect && expect->guard_id) {
				ir_ref type_ptr = ir_LOAD_A(ir_ADD_OFFSET(raw0, offsetof(zend_ffi_cdata, type)));
				ir_ref bare = ir_AND_A(type_ptr, ir_CONST_ADDR((void *) ~(uintptr_t) ZEND_FFI_TYPE_OWNED));
				ir_ref id = ir_LOAD_A(ir_ADD_OFFSET(bare, offsetof(zend_ffi_type, guard_id)));
				ir_ref if_ok = ir_IF(ir_EQ(id, ir_CONST_ADDR((void *) expect->guard_id)));
				ir_ref end_ok;

				ir_IF_TRUE(if_ok);
				zend_jit_ffi_string_inline(jit, opline, res_addr, ptr);
				end_ok = ir_END();
				ir_IF_FALSE_cold(if_ok);
				zend_jit_ffi_guard_cstr(jit, opline, raw0, res_addr);
				ir_MERGE_2(end_ok, ir_END());
			} else {
				zend_jit_ffi_string_inline(jit, opline, res_addr, ptr);
			}
		} else {
			zend_jit_ffi_guard_cstr(jit, opline, raw0, res_addr);
		}
		return 1;
	}

	size = STACK_REF(stack, 2);
	ptr0 = zend_jit_ffi_mem_ptr(jit, stack, 0, raw0);
	jit_SET_EX_OPLINE(jit, opline);
	{
		zend_long nbytes;

		if ((func == TRACE_FRAME_FFI_FUNC_MEMSET || func == TRACE_FRAME_FFI_FUNC_MEMCPY)
		 && zend_jit_ffi_const_long(jit, size, &nbytes)
		 && zend_jit_ffi_mem_inline(jit, opline, stack, func, nbytes, raw0, ptr0, res_addr)) {
			return 1;
		}
	}
	if (func == TRACE_FRAME_FFI_FUNC_MEMSET) {
		ok = ir_CALL_4(IR_I32, ir_CONST_FC_FUNC(zend_jit_ffi_do_memset),
			ptr0, STACK_REF(stack, 1), size, zend_jit_ffi_limit(jit, stack, 0, raw0));
		zend_jit_ffi_exit_on_failure(jit, opline, ok, res_addr);
		if (res_addr) {
			jit_set_Z_TYPE_INFO(jit, res_addr, IS_NULL);
		}
		return 1;
	}

	{
		ir_ref raw1 = zend_jit_ffi_raw_arg(jit, stack, 1);
		ir_ref ptr1 = zend_jit_ffi_mem_ptr(jit, stack, 1, raw1);
		uint32_t src_is_string = STACK_TYPE(stack, 1) == IS_STRING;

		if (func == TRACE_FRAME_FFI_FUNC_MEMCPY) {
			ok = ir_CALL_6(IR_I32, ir_CONST_FC_FUNC(zend_jit_ffi_do_memcpy),
				ptr0, ptr1, size,
				zend_jit_ffi_limit(jit, stack, 0, raw0),
				zend_jit_ffi_limit(jit, stack, 1, raw1),
				ir_CONST_U32(src_is_string));
			zend_jit_ffi_exit_on_failure(jit, opline, ok, res_addr);
			if (res_addr) {
				jit_set_Z_TYPE_INFO(jit, res_addr, IS_NULL);
			}
		} else {
			ir_ref ret = ir_CALL_6(IR_LONG, ir_CONST_FC_FUNC(zend_jit_ffi_do_memcmp),
				ptr0, ptr1, size,
				zend_jit_ffi_limit(jit, stack, 0, raw0),
				zend_jit_ffi_limit(jit, stack, 1, raw1),
				ir_CONST_U32((STACK_TYPE(stack, 0) == IS_STRING ? 1 : 0)
					| (src_is_string ? 2 : 0)));
			ir_ref if_err = ir_IF(ir_EQ(ret, ir_CONST_LONG(2)));

			ir_IF_TRUE_cold(if_err);
			if (res_addr) {
				jit_set_Z_TYPE_INFO(jit, res_addr, IS_UNDEF);
			}
			ir_IJMP(jit_STUB_ADDR(jit, jit_stub_exception_handler));
			ir_IF_FALSE(if_err);
			if (res_addr) {
				jit_set_Z_LVAL(jit, res_addr, ret);
				jit_set_Z_TYPE_INFO(jit, res_addr, IS_LONG);
			}
		}
	}
	return 1;
}

static int zend_jit_ffi_do_call(zend_jit_ctx         *jit,
                                const zend_op        *opline,
                                const zend_op_array  *op_array,
                                zend_ssa             *ssa,
                                const zend_ssa_op    *ssa_op,
                                zend_jit_addr         res_addr,
                                zend_jit_ffi_info    *ffi_info)
{
	zend_jit_trace_stack_frame *call = JIT_G(current_frame)->call;
	zend_jit_trace_stack *stack = call->stack;
	zend_ffi_type *type = (zend_ffi_type*)(void*)call->call_opline;
	ir_ref func_ref = call->ffi_func_ref;
	uint32_t i, num_args = TRACE_FRAME_NUM_ARGS(call);;
	ir_type ret_type = IR_VOID;
	ir_ref ref = IR_UNUSED;
	zend_ffi_type_kind type_kind;

	if (TRACE_FRAME_FFI_FUNC(call)) {
		if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_ADDR) {
			ref = STACK_REF(stack, 0);
			if (STACK_FLAGS(stack, 0) & ZREG_FFI_ZVAL_DEREF) {
				// TODO: try to remove this dereference ???
				ref = zend_jit_gc_deref(jit, ref);
			}
			if (STACK_FLAGS(stack, 0) & ZREG_FFI_ZVAL_DTOR) {
				ref = ir_CALL_1(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_zval_ffi_addr_var), ref);
			} else {
				ref = ir_CALL_1(IR_ADDR, ir_CONST_FC_FUNC(zend_jit_zval_ffi_addr), ref);
			}
			jit_set_Z_PTR(jit, res_addr, ref);
			jit_set_Z_TYPE_INFO(jit, res_addr, IS_OBJECT_EX);
			if (ssa_op->result_def >= 0) {
				ssa->var_info[ssa_op->result_def].ce = zend_ffi_api->cdata_ce;
				ssa->var_info[ssa_op->result_def].is_instanceof = 0;
			}
			//??? ffi_info[ssa_op->result_def].type = type;
			//??? ffi_info[ssa_op->result_def].info = 0;
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_ALIGNOF) {
			ref = STACK_REF(stack, 0);
			if (STACK_FLAGS(stack, 0) & ZREG_FFI_ZVAL_DEREF) {
				// TODO: try to remove this dereference ???
				ref = zend_jit_gc_deref(jit, ref);
			}
			if (STACK_FLAGS(stack, 0) & ZREG_FFI_CTYPE) {
				ref = jit_FFI_CTYPE_TYPE(jit, ref);
			} else {
				ref = jit_FFI_CDATA_TYPE(jit, ref);
			}
			ref = ir_AND_A(ref, ir_CONST_ADDR((void *) ~(uintptr_t) ZEND_FFI_TYPE_OWNED));
			ref = ir_LOAD_U32(ir_ADD_OFFSET(ref, offsetof(zend_ffi_type, align)));
			if (sizeof(void*) == 8) {
				ref = ir_ZEXT_L(ref);
			}
			jit_set_Z_LVAL(jit, res_addr, ref);
			jit_set_Z_TYPE_INFO(jit, res_addr, IS_LONG);
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_SIZEOF) {
			ref = STACK_REF(stack, 0);
			if (STACK_FLAGS(stack, 0) & ZREG_FFI_ZVAL_DEREF) {
				// TODO: try to remove this dereference ???
				ref = zend_jit_gc_deref(jit, ref);
			}
			if (STACK_FLAGS(stack, 0) & ZREG_FFI_CTYPE) {
				ref = jit_FFI_CTYPE_TYPE(jit, ref);
			} else {
				ref = jit_FFI_CDATA_TYPE(jit, ref);
			}
			ref = ir_AND_A(ref, ir_CONST_ADDR((void *) ~(uintptr_t) ZEND_FFI_TYPE_OWNED));
			ref = ir_LOAD_U32(ir_ADD_OFFSET(ref, offsetof(zend_ffi_type, size)));
			if (sizeof(void*) == 8) {
				ref = ir_ZEXT_L(ref);
			}
			jit_set_Z_LVAL(jit, res_addr, ref);
			jit_set_Z_TYPE_INFO(jit, res_addr, IS_LONG);
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_TYPEOF) {
			ref = STACK_REF(stack, 0);
			if (STACK_FLAGS(stack, 0) & ZREG_FFI_ZVAL_DEREF) {
				// TODO: try to remove this dereference ???
				ref = zend_jit_gc_deref(jit, ref);
			}
			ref = ir_AND_A(jit_FFI_CDATA_TYPE(jit, ref),
				ir_CONST_ADDR((void *) ~(uintptr_t) ZEND_FFI_TYPE_OWNED));
			ref = ir_CALL_1(IR_ADDR, ir_CONST_FUNC(zend_ffi_api->ctype_create), ref);
			jit_set_Z_PTR(jit, res_addr, ref);
			jit_set_Z_TYPE_INFO(jit, res_addr, IS_OBJECT_EX);
			if (ssa_op->result_def >= 0) {
				ssa->var_info[ssa_op->result_def].ce = zend_ffi_api->ctype_ce;
				ssa->var_info[ssa_op->result_def].is_instanceof = 0;
			}
			//??? ffi_info[ssa_op->result_def].type = type;
			//??? ffi_info[ssa_op->result_def].info = 0;
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_IS_NULL) {
			ref = STACK_REF(stack, 0);
			if (STACK_FLAGS(stack, 0) & ZREG_FFI_ZVAL_DEREF) {
				// TODO: try to remove this dereference ???
				ref = zend_jit_gc_deref(jit, ref);
			}
			ref = jit_FFI_CDATA_PTR(jit, ref);
			if (STACK_FLAGS(stack, 0) & ZREG_FFI_PTR_LOAD) {
				ref = ir_LOAD_A(ref);
			}
			ref = ir_ADD_U32(ir_ZEXT_U32(ir_EQ(ref, IR_NULL)), ir_CONST_U32(IS_FALSE));
			jit_set_Z_TYPE_INFO_ex(jit, res_addr, ref);
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_FREE) {
			ref = STACK_REF(stack, 0);
			if (STACK_FLAGS(stack, 0) & ZREG_FFI_ZVAL_DEREF) {
				// TODO: try to remove this dereference ???
				ref = zend_jit_gc_deref(jit, ref);
			}
			ir_CALL_1(IR_VOID, ir_CONST_FUNC(zend_ffi_api->cdata_free), ref);
			if (res_addr) {
				jit_set_Z_TYPE_INFO(jit, res_addr, IS_NULL);
			}
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_MEMCPY
				|| TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_MEMCMP
				|| TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_MEMSET
				|| TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_STRING) {
			if (!zend_jit_ffi_mem_op(jit, opline, call, res_addr)) {
				return 0;
			}
			goto cleanup;
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_NEW) {
			if (res_addr) {
				uint32_t flags = ZEND_FFI_FLAG_OWNED;

				if (num_args > 1 && STACK_TYPE(stack, 1) == IS_FALSE) {
					flags &= ~ZEND_FFI_FLAG_OWNED;
				}
				if (num_args > 2 && STACK_TYPE(stack, 2) == IS_TRUE) {
					flags |= ZEND_FFI_FLAG_PERSISTENT;
				}
				// TODO: ZEND_FFI_FLAG_CONST flag ???
				ref = zend_jit_calloc(jit, type->size, (flags & ZEND_FFI_FLAG_PERSISTENT) != 0, opline, op_array);
				ref = ir_CALL_2(IR_ADDR, ir_CONST_FUNC(zend_ffi_api->cdata_create), ref, ir_CONST_ADDR(type));
				ir_STORE(ir_ADD_OFFSET(ref, offsetof(zend_ffi_cdata, flags)), ir_CONST_U32(flags));
				jit_set_Z_PTR(jit, res_addr, ref);
				jit_set_Z_TYPE_INFO(jit, res_addr, IS_OBJECT_EX);
				if (ssa_op->result_def >= 0) {
					ssa->var_info[ssa_op->result_def].ce = zend_ffi_api->cdata_ce;
					ssa->var_info[ssa_op->result_def].is_instanceof = 0;
					ffi_info[ssa_op->result_def].type = type;
					ffi_info[ssa_op->result_def].info = 0;
				}
			}
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_CAST) {
			ZEND_ASSERT(STACK_TYPE(stack, 1) == IS_OBJECT);
			ref = STACK_REF(stack, 1);
			if (res_addr) {
				jit_set_Z_PTR(jit, res_addr, ref);
				jit_set_Z_TYPE_INFO(jit, res_addr, IS_OBJECT_EX);
				if (ssa_op->result_def >= 0) {
					ssa->var_info[ssa_op->result_def].ce = zend_ffi_api->cdata_ce;
					ssa->var_info[ssa_op->result_def].is_instanceof = 0;
					ffi_info[ssa_op->result_def].type = type;
					ffi_info[ssa_op->result_def].info = 0;
				}
			} else {
				// TODO: release object ???
				ZEND_UNREACHABLE();
			}
		} else if (TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_TYPE) {
			if (res_addr) {
				ref = ir_CONST_ADDR(type);
				ref = ir_CALL_1(IR_ADDR, ir_CONST_FUNC(zend_ffi_api->ctype_create), ref);
				jit_set_Z_PTR(jit, res_addr, ref);
				jit_set_Z_TYPE_INFO(jit, res_addr, IS_OBJECT_EX);
				if (ssa_op->result_def >= 0) {
					ssa->var_info[ssa_op->result_def].ce = zend_ffi_api->ctype_ce;
					ssa->var_info[ssa_op->result_def].is_instanceof = 0;
					ffi_info[ssa_op->result_def].type = type;
					ffi_info[ssa_op->result_def].info = 0;
				}
			}
		} else {
			ZEND_UNREACHABLE();
		}
		goto cleanup;
	}

	ZEND_ASSERT(type->kind == ZEND_FFI_TYPE_FUNC);

	type_kind = ZEND_FFI_TYPE(type->func.ret_type)->kind;
	if (type_kind == ZEND_FFI_TYPE_ENUM) {
		type_kind = ZEND_FFI_TYPE(type->func.ret_type)->enumeration.kind;
	}
	switch (type_kind) {
		case ZEND_FFI_TYPE_VOID:
			ret_type = IR_VOID;
			break;
		case ZEND_FFI_TYPE_FLOAT:
			ret_type = IR_FLOAT;
			break;
		case ZEND_FFI_TYPE_DOUBLE:
			ret_type = IR_DOUBLE;
			break;
		case ZEND_FFI_TYPE_UINT8:
			ret_type = IR_U8;
			break;
		case ZEND_FFI_TYPE_SINT8:
			ret_type = IR_I8;
			break;
		case ZEND_FFI_TYPE_UINT16:
			ret_type = IR_U16;
			break;
		case ZEND_FFI_TYPE_SINT16:
			ret_type = IR_I16;
			break;
		case ZEND_FFI_TYPE_UINT32:
			ret_type = IR_U32;
			break;
		case ZEND_FFI_TYPE_SINT32:
			ret_type = IR_I32;
			break;
#ifdef ZEND_ENABLE_ZVAL_LONG64
		case ZEND_FFI_TYPE_UINT64:
			ret_type = IR_U64;
			break;
		case ZEND_FFI_TYPE_SINT64:
			ret_type = IR_I64;
			break;
#endif
		case ZEND_FFI_TYPE_BOOL:
			ret_type = IR_BOOL;
			break;
		case ZEND_FFI_TYPE_CHAR:
			ret_type = IR_CHAR;
			break;
		case ZEND_FFI_TYPE_POINTER:
			ret_type = IR_ADDR;
			break;
		default:
			ZEND_UNREACHABLE();
	}

	if (!IR_IS_CONST_REF(func_ref)) {
		func_ref = ir_LOAD_A(jit_FFI_CDATA_PTR(jit, func_ref));
		if (type->func.abi == ZEND_FFI_ABI_FASTCALL) {
			func_ref = ir_CAST_FC_FUNC(func_ref);
		}
	}

	if (num_args) {
		ir_ref *args = alloca(sizeof(ir_ref) * num_args);

		for (i = 0; i < num_args; i++) {
			uint8_t type = STACK_TYPE(stack, i);
			ir_ref ref = STACK_REF(stack, i);

			if (type == IS_STRING) {
				ref = ir_ADD_OFFSET(ref, offsetof(zend_string, val));
			} else if (type == IS_OBJECT) {
				ref = jit_FFI_CDATA_PTR(jit, ref);
				if (STACK_FLAGS(stack, i) & ZREG_FFI_PTR_LOAD) {
					ref = ir_LOAD_A(ref);
				}
			}
			args[i] = ref;
		}
		ref = ir_CALL_N(ret_type, func_ref, num_args, args);
	} else {
		ZEND_ASSERT(!type->func.args);
		ref = ir_CALL(ret_type, func_ref);
	}

	if (RETURN_VALUE_USED(opline)) {
		zend_ffi_type *ret_type = ZEND_FFI_TYPE(type->func.ret_type);
		uint32_t res_type = IS_UNDEF;

		type_kind = ret_type->kind;
		if (type_kind == ZEND_FFI_TYPE_ENUM) {
			type_kind = ret_type->enumeration.kind;
		}
		switch (type_kind) {
			case ZEND_FFI_TYPE_VOID:
				res_type = IS_NULL;
				break;
			case ZEND_FFI_TYPE_FLOAT:
				jit_set_Z_DVAL(jit, res_addr, ir_F2D(ref));
				res_type = IS_DOUBLE;
				break;
			case ZEND_FFI_TYPE_DOUBLE:
				jit_set_Z_DVAL(jit, res_addr, ref);
				res_type = IS_DOUBLE;
				break;
			case ZEND_FFI_TYPE_UINT8:
				jit_set_Z_LVAL(jit, res_addr, ir_ZEXT_L(ref));
				res_type = IS_LONG;
				break;
			case ZEND_FFI_TYPE_SINT8:
				jit_set_Z_LVAL(jit, res_addr, ir_SEXT_L(ref));
				res_type = IS_LONG;
				break;
			case ZEND_FFI_TYPE_UINT16:
				jit_set_Z_LVAL(jit, res_addr, ir_ZEXT_L(ref));
				res_type = IS_LONG;
				break;
			case ZEND_FFI_TYPE_SINT16:
				jit_set_Z_LVAL(jit, res_addr, ir_SEXT_L(ref));
				res_type = IS_LONG;
				break;
#ifdef ZEND_ENABLE_ZVAL_LONG64
			case ZEND_FFI_TYPE_UINT32:
				jit_set_Z_LVAL(jit, res_addr, ir_ZEXT_L(ref));
				res_type = IS_LONG;
				break;
			case ZEND_FFI_TYPE_SINT32:
				jit_set_Z_LVAL(jit, res_addr, ir_SEXT_L(ref));
				res_type = IS_LONG;
				break;
			case ZEND_FFI_TYPE_UINT64:
				jit_set_Z_LVAL(jit, res_addr, ref);
				res_type = IS_LONG;
				break;
			case ZEND_FFI_TYPE_SINT64:
				jit_set_Z_LVAL(jit, res_addr, ref);
				res_type = IS_LONG;
				break;
#else
			case ZEND_FFI_TYPE_UINT32:
				jit_set_Z_LVAL(jit, res_addr, ref);
				res_type = IS_LONG;
				break;
			case ZEND_FFI_TYPE_SINT32:
				jit_set_Z_LVAL(jit, res_addr, ref);
				res_type = IS_LONG;
				break;
#endif
			case ZEND_FFI_TYPE_BOOL:
				jit_set_Z_TYPE_INFO(jit, res_addr,
					ir_ADD_U32(ir_ZEXT_U32(ref), ir_CONST_U32(IS_FALSE)));
				goto cleanup;
			case ZEND_FFI_TYPE_CHAR:
				jit_set_Z_PTR(jit, res_addr, ir_LOAD_A(
					ir_ADD_A(ir_CONST_ADDR(zend_one_char_string),
						ir_MUL_L(ir_ZEXT_L(ref), ir_CONST_LONG(sizeof(void*))))));
				res_type = IS_STRING;
				break;
			case ZEND_FFI_TYPE_POINTER:
				 if ((ret_type->attr & ZEND_FFI_ATTR_CONST)
				  && ZEND_FFI_TYPE(ret_type->pointer.type)->kind == ZEND_FFI_TYPE_CHAR) {
					ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_string), jit_ZVAL_ADDR(jit, res_addr), ref);
					goto cleanup;
				 } else {
					ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_ffi_ptr),
						jit_ZVAL_ADDR(jit, res_addr), ir_CONST_ADDR(ret_type), ref);
					ZEND_ASSERT(ssa_op->result_def >= 0);
					ssa->var_info[ssa_op->result_def].ce = zend_ffi_api->cdata_ce;
					ssa->var_info[ssa_op->result_def].is_instanceof = 0;
					ffi_info[ssa_op->result_def].type = type;
					ffi_info[ssa_op->result_def].info = 0;
					goto cleanup;
				 }
				 break;
			default:
				ZEND_UNREACHABLE();
		}

		if (Z_MODE(res_addr) != IS_REG) {
			jit_set_Z_TYPE_INFO(jit, res_addr, res_type);
		}
	}

cleanup:
	if (num_args) {
		zend_jit_trace_stack *stack = call->stack;

		for (i = 0; i < num_args; i++) {
			if (STACK_FLAGS(stack, i) & ZREG_FFI_ZVAL_DTOR) {
				uint8_t type =  STACK_TYPE(stack, i);
				ir_ref ref = STACK_REF(stack, i);

				if (STACK_FLAGS(stack, i) & ZREG_FFI_ZVAL_DEREF) {
					ir_ref if_not_zero = ir_IF(jit_GC_DELREF(jit, ref));
					ir_IF_FALSE(if_not_zero);
					jit_ZVAL_DTOR(jit, ref, MAY_BE_REF|MAY_BE_ANY, opline);
					ir_MERGE_WITH_EMPTY_TRUE(if_not_zero); /* don't add to GC roots */
				} else if (type == IS_STRING) {
					ir_ref if_interned = ir_IF(ir_AND_U32(
						ir_LOAD_U32(ir_ADD_OFFSET(ref, offsetof(zend_refcounted, gc.u.type_info))),
						ir_CONST_U32(IS_STR_INTERNED)));
					ir_IF_FALSE(if_interned);
					ir_ref if_not_zero = ir_IF(jit_GC_DELREF(jit, ref));
					ir_IF_FALSE(if_not_zero);
					jit_ZVAL_DTOR(jit, ref, MAY_BE_STRING, opline);
					ir_MERGE_WITH_EMPTY_TRUE(if_not_zero);
					ir_MERGE_WITH_EMPTY_TRUE(if_interned);
				} else if (type == IS_OBJECT) {
					ir_ref if_not_zero = ir_IF(jit_GC_DELREF(jit, ref));
					ir_IF_FALSE(if_not_zero);
					jit_ZVAL_DTOR(jit, ref, MAY_BE_OBJECT, opline);
					ir_MERGE_WITH_EMPTY_TRUE(if_not_zero); /* don't add to GC roots */
				} else {
					ZEND_ASSERT(0);
				}
			}
		}
	}

	if (!TRACE_FRAME_FFI_FUNC(call)
	 || TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_NEW
	 || TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_CAST
	 || TRACE_FRAME_FFI_FUNC(call) == TRACE_FRAME_FFI_FUNC_TYPE) {
		func_ref = call->ffi_func_ref;
		if (func_ref && !IR_IS_CONST_REF(func_ref)) {
			ir_ref if_not_zero = ir_IF(jit_GC_DELREF(jit, func_ref));
			ir_IF_FALSE(if_not_zero);
			jit_ZVAL_DTOR(jit, func_ref, MAY_BE_OBJECT, opline);
			ir_MERGE_WITH_EMPTY_TRUE(if_not_zero); /* don't add to GC roots */
		}
		if (TRACE_FRAME_FFI_OBJ_DTOR(call)) {
			ir_ref obj_ref = call->ffi_obj_ref;

			ZEND_ASSERT(obj_ref && !IR_IS_CONST_REF(obj_ref));
			ir_ref if_not_zero = ir_IF(jit_GC_DELREF(jit, obj_ref));
			ir_IF_FALSE(if_not_zero);
			jit_ZVAL_DTOR(jit, obj_ref, MAY_BE_OBJECT, opline);
			ir_MERGE_WITH_EMPTY_TRUE(if_not_zero); /* don't add to GC roots */
		}
	}

	return 1;
}

static int zend_jit_ffi_type_guard(zend_jit_ctx *jit, const zend_op *opline, ir_ref obj_ref, zend_ffi_type *ffi_type)
{
	int32_t exit_point = zend_jit_trace_get_exit_point(opline, 0);
	const void *exit_addr = zend_jit_trace_get_exit_addr(exit_point);

	if (!exit_addr) {
		return 0;
	}

	ir_ref type_ptr = ir_LOAD_A(ir_ADD_OFFSET(obj_ref, offsetof(zend_ffi_cdata, type)));
	ir_ref bare = ir_AND_A(type_ptr, ir_CONST_ADDR((void *) ~(uintptr_t) ZEND_FFI_TYPE_OWNED));
	zend_ffi_type *expect = ZEND_FFI_TYPE(ffi_type);
	uintptr_t expect_id = expect->guard_id;
	ir_ref id, pointee;

	if (expect_id != 0) {
		id = ir_LOAD_A(ir_ADD_OFFSET(bare, offsetof(zend_ffi_type, guard_id)));
		ir_GUARD(ir_EQ(id, ir_CONST_ADDR((void *) expect_id)), ir_CONST_ADDR(exit_addr));
	} else if (expect->kind == ZEND_FFI_TYPE_POINTER
			&& expect->pointer.type
			&& ZEND_FFI_TYPE(expect->pointer.type)->guard_id != 0) {
		ir_GUARD(ir_EQ(ir_LOAD_U32(bare), ir_CONST_U32(ZEND_FFI_TYPE_POINTER)), ir_CONST_ADDR(exit_addr));
		pointee = ir_AND_A(
			ir_LOAD_A(ir_ADD_OFFSET(bare, offsetof(zend_ffi_type, pointer.type))),
			ir_CONST_ADDR((void *) ~(uintptr_t) ZEND_FFI_TYPE_OWNED));
		id = ir_LOAD_A(ir_ADD_OFFSET(pointee, offsetof(zend_ffi_type, guard_id)));
		ir_GUARD(ir_EQ(id, ir_CONST_ADDR((void *) ZEND_FFI_TYPE(expect->pointer.type)->guard_id)),
			ir_CONST_ADDR(exit_addr));
	} else {
		ir_GUARD(ir_EQ(type_ptr, ir_CONST_ADDR(ffi_type)), ir_CONST_ADDR(exit_addr));
	}

	return 1;
}

static int zend_jit_ffi_abc(zend_jit_ctx       *jit,
                            const zend_op      *opline,
                            zend_ffi_type      *ffi_type,
                            uint32_t            op2_info,
                            zend_jit_addr       op2_addr,
                            zend_ssa_range     *op2_range)
{
	int32_t exit_point;
	const void *exit_addr;

	bool unbounded;
	bool min_ok, max_ok;
	zend_long length;

	ZEND_ASSERT(op2_info == MAY_BE_LONG);
	if (ffi_type->kind != ZEND_FFI_TYPE_ARRAY) {
		return 1;
	}

	/* PHP rejects every negative index. A zero length, VLA or incomplete array has no upper bound. */
	unbounded = (ffi_type->attr & (ZEND_FFI_ATTR_VLA|ZEND_FFI_ATTR_INCOMPLETE_ARRAY))
		|| ffi_type->array.length == 0;
	length = unbounded ? 0 : ffi_type->array.length;

	if (Z_MODE(op2_addr) == IS_CONST_ZVAL) {
		zval *zv = Z_ZV(op2_addr);
		ZEND_ASSERT(Z_TYPE_P(zv) == IS_LONG);
		if (Z_LVAL_P(zv) < 0 || (!unbounded && Z_LVAL_P(zv) >= length)) {
			exit_point = zend_jit_trace_get_exit_point(opline, 0);
			exit_addr = zend_jit_trace_get_exit_addr(exit_point);
			if (!exit_addr) {
				return 0;
			}
			jit_SIDE_EXIT(jit, ir_CONST_ADDR(exit_addr));
		}
		return 1;
	}

	min_ok = op2_range && op2_range->min >= 0;
	max_ok = unbounded || (op2_range && op2_range->max < length);
	if (min_ok && max_ok) {
		return 1;
	}
	if (op2_range && (op2_range->max < 0 || (!unbounded && op2_range->min >= length))) {
		exit_point = zend_jit_trace_get_exit_point(opline, 0);
		exit_addr = zend_jit_trace_get_exit_addr(exit_point);
		if (!exit_addr) {
			return 0;
		}
		jit_SIDE_EXIT(jit, ir_CONST_ADDR(exit_addr));
		return 1;
	}

	exit_point = zend_jit_trace_get_exit_point(opline, 0);
	exit_addr = zend_jit_trace_get_exit_addr(exit_point);
	if (!exit_addr) {
		return 0;
	}
	if (!min_ok && !unbounded && !max_ok) {
		/* A negative index is huge when read as unsigned, so one compare covers both bounds. */
		ir_GUARD(ir_ULT(jit_Z_LVAL(jit, op2_addr), ir_CONST_LONG(length)), ir_CONST_ADDR(exit_addr));
	} else {
		if (!min_ok) {
			ir_GUARD(ir_GE(jit_Z_LVAL(jit, op2_addr), ir_CONST_LONG(0)), ir_CONST_ADDR(exit_addr));
		}
		if (!unbounded && !max_ok) {
			ir_GUARD(ir_LT(jit_Z_LVAL(jit, op2_addr), ir_CONST_LONG(length)), ir_CONST_ADDR(exit_addr));
		}
	}

	return 1;
}

static int zend_jit_ffi_read(zend_jit_ctx       *jit,
                             zend_ssa           *ssa,
                             zend_jit_ffi_info  *ffi_info,
                             zend_ffi_type      *ffi_type,
                             ir_ref              ptr,
                             zend_jit_addr       res_addr,
                             int                 res_def)
{
	uint32_t res_type;
	zend_ffi_type_kind type_kind = ffi_type->kind;

	if (type_kind == ZEND_FFI_TYPE_ENUM) {
		type_kind = ffi_type->enumeration.kind;
	}
	switch (type_kind) {
		case ZEND_FFI_TYPE_FLOAT:
			jit_set_Z_DVAL(jit, res_addr, ir_F2D(ir_LOAD_F(ptr)));
			res_type = IS_DOUBLE;
			break;
		case ZEND_FFI_TYPE_DOUBLE:
			jit_set_Z_DVAL(jit, res_addr, ir_LOAD_D(ptr));
			res_type = IS_DOUBLE;
			break;
		case ZEND_FFI_TYPE_UINT8:
			jit_set_Z_LVAL(jit, res_addr, ir_ZEXT_L(ir_LOAD_U8(ptr)));
			res_type = IS_LONG;
			break;
		case ZEND_FFI_TYPE_SINT8:
			jit_set_Z_LVAL(jit, res_addr, ir_SEXT_L(ir_LOAD_I8(ptr)));
			res_type = IS_LONG;
			break;
		case ZEND_FFI_TYPE_UINT16:
			jit_set_Z_LVAL(jit, res_addr, ir_ZEXT_L(ir_LOAD_U16(ptr)));
			res_type = IS_LONG;
			break;
		case ZEND_FFI_TYPE_SINT16:
			jit_set_Z_LVAL(jit, res_addr, ir_SEXT_L(ir_LOAD_I16(ptr)));
			res_type = IS_LONG;
			break;
#ifdef ZEND_ENABLE_ZVAL_LONG64
		case ZEND_FFI_TYPE_UINT32:
			jit_set_Z_LVAL(jit, res_addr, ir_ZEXT_L(ir_LOAD_U32(ptr)));
			res_type = IS_LONG;
			break;
		case ZEND_FFI_TYPE_SINT32:
			jit_set_Z_LVAL(jit, res_addr, ir_SEXT_L(ir_LOAD_I32(ptr)));
			res_type = IS_LONG;
			break;
		case ZEND_FFI_TYPE_UINT64:
			jit_set_Z_LVAL(jit, res_addr, ir_LOAD_U64(ptr));
			res_type = IS_LONG;
			break;
		case ZEND_FFI_TYPE_SINT64:
			jit_set_Z_LVAL(jit, res_addr, ir_LOAD_I64(ptr));
			res_type = IS_LONG;
			break;
#else
		case ZEND_FFI_TYPE_UINT32:
			jit_set_Z_LVAL(jit, res_addr, ir_LOAD_U32(ptr));
			res_type = IS_LONG;
			break;
		case ZEND_FFI_TYPE_SINT32:
			jit_set_Z_LVAL(jit, res_addr, ir_LOAD_I32(ptr));
			res_type = IS_LONG;
			break;
#endif
		case ZEND_FFI_TYPE_BOOL:
			jit_set_Z_TYPE_INFO(jit, res_addr,
				ir_ADD_U32(ir_ZEXT_U32(ir_LOAD_U8(ptr)), ir_CONST_U32(IS_FALSE)));
			return 1;
		case ZEND_FFI_TYPE_CHAR:
			jit_set_Z_PTR(jit, res_addr, ir_LOAD_A(
				ir_ADD_A(ir_CONST_ADDR(zend_one_char_string),
					ir_MUL_L(ir_ZEXT_L(ir_LOAD_U8(ptr)), ir_CONST_LONG(sizeof(void*))))));
			res_type = IS_STRING;
			break;
		case ZEND_FFI_TYPE_ARRAY:
		case ZEND_FFI_TYPE_STRUCT:
			ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_ffi_obj),
				jit_ZVAL_ADDR(jit, res_addr), ir_CONST_ADDR(ffi_type), ptr);
			if (res_def >= 0) {
				ssa->var_info[res_def].ce = zend_ffi_api->cdata_ce;
				ssa->var_info[res_def].is_instanceof = 0;
				ffi_info[res_def].type = ffi_type;
				ffi_info[res_def].info = 0;
			}
			return 1;
		case ZEND_FFI_TYPE_POINTER:
			 if ((ffi_type->attr & ZEND_FFI_ATTR_CONST)
			  && ZEND_FFI_TYPE(ffi_type->pointer.type)->kind == ZEND_FFI_TYPE_CHAR) {
				ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_string), jit_ZVAL_ADDR(jit, res_addr), ptr);
				return 1;
			 } else {
				ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_ffi_ptr),
					jit_ZVAL_ADDR(jit, res_addr), ir_CONST_ADDR(ffi_type), ir_LOAD_A(ptr));
				if (res_def >= 0) {
					ssa->var_info[res_def].ce = zend_ffi_api->cdata_ce;
					ssa->var_info[res_def].is_instanceof = 0;
					ffi_info[res_def].type = ffi_type;
					ffi_info[res_def].info = 0;
				}
				return 1;
			 }
			 break;
			break;
		default:
			ZEND_UNREACHABLE();
	}

	if (Z_MODE(res_addr) != IS_REG) {
		jit_set_Z_TYPE_INFO(jit, res_addr, res_type);
	}

	return 1;
}

static ir_ref zend_jit_ffi_guard(zend_jit_ctx       *jit,
                                 const zend_op      *opline,
                                 zend_ssa           *ssa,
                                 int                 use,
                                 int                 def,
                                 uint32_t            info,
                                 zend_jit_addr       addr,
                                 zend_ffi_type      *ffi_type,
                                 zend_jit_ffi_info  *ffi_info)
{
	ir_ref ref;

	/* MAY_BE_GUARD may be added by zend_jit_fetch_reference() */
	ZEND_ASSERT((info & (/*MAY_BE_GUARD|*/MAY_BE_REF|MAY_BE_ANY|MAY_BE_UNDEF)) == MAY_BE_OBJECT);

	/* A field address reused from the parent CData has no object to guard. */
	if (ffi_info && use >= 0 && (ffi_info[use].info & FFI_UNBOXED)) {
		if (!ffi_info[use].data_ptr || ffi_info[use].type != ffi_type) {
			return 0;
		}
		if (def >= 0 && def != use) {
			ffi_info[def].data_ptr = ffi_info[use].data_ptr;
			ffi_info[def].type = ffi_type;
			ffi_info[def].info = (ffi_info[def].info & ~FFI_TYPE_GUARD) | FFI_UNBOXED;
		}
		return ffi_info[use].data_ptr;
	}

	/* The preheader already checked this object and loaded cdata->ptr. */
	if (ffi_info && use >= 0 && ffi_info[use].data_ptr
	 && ffi_info[use].type == ffi_type
	 && !(ffi_info[use].info & FFI_TYPE_GUARD)
	 && ssa->var_info
	 && ssa->var_info[use].ce == zend_ffi_api->cdata_ce) {
		if (def >= 0) {
			ssa->var_info[def].type |= MAY_BE_CLASS_GUARD;
			ssa->var_info[def].ce = zend_ffi_api->cdata_ce;
			ssa->var_info[def].is_instanceof = 0;
			if (def != use) {
				ffi_info[def].data_ptr = ffi_info[use].data_ptr;
				ffi_info[def].type = ffi_type;
				ffi_info[def].info &= ~FFI_TYPE_GUARD;
			}
		}
		return ffi_info[use].data_ptr;
	}

	ref = jit_Z_PTR(jit, addr);
	if (ssa->var_info && use >= 0) {
		if (ssa->var_info[use].ce != zend_ffi_api->cdata_ce) {
			if (!zend_jit_class_guard(jit, opline, ref, zend_ffi_api->cdata_ce)) {
				return 0;
			}
			ssa->var_info[use].type |= MAY_BE_CLASS_GUARD;
			ssa->var_info[use].ce = zend_ffi_api->cdata_ce;
			ssa->var_info[use].is_instanceof = 0;
		}
		if (def >= 0) {
			ssa->var_info[def].type |= MAY_BE_CLASS_GUARD;
			ssa->var_info[def].ce = zend_ffi_api->cdata_ce;
			ssa->var_info[def].is_instanceof = 0;
		}
	}

	if (ffi_info && use >= 0) {
		if (ffi_info[use].type != ffi_type
		  || (ffi_info[use].info & FFI_TYPE_GUARD)) {
			if (!zend_jit_ffi_type_guard(jit, opline, ref, ffi_type)) {
				return 0;
			}
			ffi_info[use].info &= ~FFI_TYPE_GUARD;
			ffi_info[use].type = ffi_type;
		}
		if (def >= 0) {
			ffi_info[def].info &= ~FFI_TYPE_GUARD;
			ffi_info[def].type = ffi_type;
			if (use >= 0) {
				ffi_info[def].data_ptr = ffi_info[use].data_ptr;
			}
		}
	}

	return ref;
}

/* Trace records carry the following JMP inside the comparison, the same way zend_jit_trace_op_len() does. */
static int zend_jit_ffi_trace_op_len(const zend_op *opline)
{
	int len;

	switch (opline->opcode) {
		case ZEND_ASSIGN_DIM:
		case ZEND_ASSIGN_OBJ:
		case ZEND_ASSIGN_STATIC_PROP:
		case ZEND_ASSIGN_DIM_OP:
		case ZEND_ASSIGN_OBJ_OP:
		case ZEND_ASSIGN_STATIC_PROP_OP:
		case ZEND_ASSIGN_OBJ_REF:
		case ZEND_ASSIGN_STATIC_PROP_REF:
		case ZEND_FRAMELESS_ICALL_3:
			return 2;
		case ZEND_RECV_INIT:
			len = 1;
			opline++;
			while (opline->opcode == ZEND_RECV_INIT) {
				len++;
				opline++;
			}
			return len;
		case ZEND_BIND_GLOBAL:
			len = 1;
			opline++;
			while (opline->opcode == ZEND_BIND_GLOBAL) {
				len++;
				opline++;
			}
			return len;
		default:
			if ((opline->result_type & (IS_SMART_BRANCH_JMPZ|IS_SMART_BRANCH_JMPNZ)) != 0) {
				return 2;
			}
			return 1;
	}
}

static bool zend_jit_ffi_is_send(uint8_t opcode)
{
	switch (opcode) {
		case ZEND_SEND_VAL:
		case ZEND_SEND_VAR:
		case ZEND_SEND_VAR_EX:
		case ZEND_SEND_VAL_EX:
		case ZEND_SEND_REF:
		case ZEND_SEND_VAR_NO_REF:
		case ZEND_SEND_VAR_NO_REF_EX:
		case ZEND_SEND_USER:
		case ZEND_SEND_ARRAY:
		case ZEND_SEND_UNPACK:
		case ZEND_SEND_FUNC_ARG:
		case ZEND_SEND_PLACEHOLDER:
			return true;
		default:
			return false;
	}
}

static zend_jit_trace_rec *zend_jit_ffi_skip_meta(zend_jit_trace_rec *q)
{
	while (q->op == ZEND_JIT_TRACE_OP1_TYPE
		|| q->op == ZEND_JIT_TRACE_OP2_TYPE
		|| q->op == ZEND_JIT_TRACE_OP3_TYPE
		|| q->op == ZEND_JIT_TRACE_VAL_INFO
		|| q->op == ZEND_JIT_TRACE_OP1_FFI_TYPE
		|| q->op == ZEND_JIT_TRACE_OP2_FFI_TYPE
		|| q->op == ZEND_JIT_TRACE_OP3_FFI_TYPE
		|| q->op == ZEND_JIT_TRACE_OP1_FFI_SYMBOLS) {
		q++;
	}
	return q;
}

static bool zend_jit_ffi_is_dim(uint8_t opcode)
{
	return opcode == ZEND_FETCH_DIM_R
		|| opcode == ZEND_FETCH_DIM_IS
		|| opcode == ZEND_FETCH_DIM_W
		|| opcode == ZEND_FETCH_DIM_RW
		|| opcode == ZEND_ASSIGN_DIM
		|| opcode == ZEND_ASSIGN_DIM_OP;
}

/* for ($i = 0; $i < $len; $i++) keeps a per-iteration "i < length" check when $len has no
 * range. One preheader guard "$len <= length" makes that check redundant for the whole loop. */
static void zend_jit_ffi_hoist_index_bound(zend_jit_ctx *jit, const zend_op_array *op_array, zend_ssa *ssa, zend_jit_trace_rec *trace_buffer, const zend_op *loop_opline)
{
	zend_jit_trace_rec *p;
	const zend_ssa_op *ssa_op;
	int idx = -1, limit = -1, nearly = 0, i;
	int early[8];
	bool inclusive = false, armed = false, matched = false, early_overflow = false;
	zend_long tight = ZEND_LONG_MAX;

	if (!ssa->ops || !loop_opline) {
		return;
	}

	ssa_op = ssa->ops;
	for (p = trace_buffer + ZEND_JIT_TRACE_START_REC_SIZE; p->op != ZEND_JIT_TRACE_END; p++) {
		const zend_op *opline;

		if (p->op == ZEND_JIT_TRACE_ENTER || p->op == ZEND_JIT_TRACE_BACK) {
			return;
		}
		if (p->op != ZEND_JIT_TRACE_VM) {
			continue;
		}
		opline = p->opline;
		if (!opline) {
			return;
		}
		if (zend_jit_ffi_is_send(opline->opcode)) {
			return;
		}

		if ((opline->opcode == ZEND_IS_SMALLER || opline->opcode == ZEND_IS_SMALLER_OR_EQUAL)
		 && (opline->result_type & (IS_SMART_BRANCH_JMPZ|IS_SMART_BRANCH_JMPNZ))
		 && opline->op2_type == IS_CV
		 && ssa_op->op1_use >= 0
		 && ssa_op->op2_use >= 0
		 && ssa_op->op1_use != ssa_op->op2_use
		 && ssa_op->op2_use < ssa->vars_count
		 && ssa_op->op1_use < ssa->vars_count) {
			zend_jit_trace_rec *branch = zend_jit_ffi_skip_meta(p + 1);
			bool exit_if_true = false;

			if ((branch->op == ZEND_JIT_TRACE_VM || branch->op == ZEND_JIT_TRACE_END)
			 && zend_jit_trace_get_exit_opline(branch, opline + 1, &exit_if_true)
			 && !exit_if_true) {
				int lim = ssa_op->op2_use;
				zend_ssa_var_info *linfo = &ssa->var_info[lim];
				zend_ssa_var_info *iinfo = &ssa->var_info[ssa_op->op1_use];
				bool invariant = ssa->vars[lim].definition < 0
					&& !ssa->vars[lim].definition_phi
					&& !ssa->vars[lim].phi_use_chain
					&& ssa->vars[lim].alias == NO_ALIAS
					&& ssa->vars[lim].var >= 0
					&& (uint32_t) ssa->vars[lim].var < op_array->last_var
					&& (linfo->type & (MAY_BE_GUARD|MAY_BE_REF|MAY_BE_ANY|MAY_BE_UNDEF)) == MAY_BE_LONG;
				bool nonneg = iinfo->has_range
					&& iinfo->range.min >= 0
					&& !iinfo->range.underflow
					&& !iinfo->range.overflow;

				if (invariant && nonneg) {
					bool incl = opline->opcode == ZEND_IS_SMALLER_OR_EQUAL;

					if (!armed) {
						idx = ssa_op->op1_use;
						limit = lim;
						inclusive = incl;
						armed = true;
					} else if (idx != ssa_op->op1_use || limit != lim || inclusive != incl) {
						return;
					}
				}
			}
		} else if (zend_jit_ffi_is_dim(opline->opcode)) {
			int use = ssa_op->op2_use;

			if (!armed) {
				if (use >= 0) {
					if (nearly < 8) {
						early[nearly++] = use;
					} else {
						early_overflow = true;
					}
				}
			} else if (use == idx) {
				zend_ffi_type *type = NULL;
				zend_jit_trace_rec *q = p + 1;

				while (q->op == ZEND_JIT_TRACE_OP1_TYPE
					|| q->op == ZEND_JIT_TRACE_OP2_TYPE
					|| q->op == ZEND_JIT_TRACE_OP3_TYPE
					|| q->op == ZEND_JIT_TRACE_VAL_INFO
					|| q->op == ZEND_JIT_TRACE_OP1_FFI_TYPE
					|| q->op == ZEND_JIT_TRACE_OP2_FFI_TYPE
					|| q->op == ZEND_JIT_TRACE_OP3_FFI_TYPE
					|| q->op == ZEND_JIT_TRACE_OP1_FFI_SYMBOLS) {
					if (q->op == ZEND_JIT_TRACE_OP1_FFI_TYPE && q->ptr) {
						type = ZEND_FFI_TYPE((zend_ffi_type *) q->ptr);
					}
					q++;
				}
				if (!type
				 || type->kind != ZEND_FFI_TYPE_ARRAY
				 || (type->attr & (ZEND_FFI_ATTR_VLA|ZEND_FFI_ATTR_INCOMPLETE_ARRAY))
				 || type->array.length <= 0) {
					/* A pointer or an unbounded array has no upper check to remove.
					 * Anything else sharing this index keeps its own check, so the
					 * index range must stay wide. */
					if (!(type
					 && (type->kind == ZEND_FFI_TYPE_POINTER
					  || (type->kind == ZEND_FFI_TYPE_ARRAY
					   && ((type->attr & (ZEND_FFI_ATTR_VLA|ZEND_FFI_ATTR_INCOMPLETE_ARRAY))
					    || type->array.length == 0))))) {
						return;
					}
				} else if (type->array.length < tight) {
					tight = type->array.length;
					matched = true;
				} else {
					matched = true;
				}
			}
		}

		ssa_op += zend_jit_ffi_trace_op_len(opline);
	}

	if (!armed || !matched || idx < 0 || limit < 0 || early_overflow || tight <= 0) {
		return;
	}
	for (i = 0; i < nearly; i++) {
		if (early[i] == idx) {
			return;
		}
	}

	{
		zend_ssa_var_info *info = &ssa->var_info[idx];
		zend_long guard_max = inclusive ? tight - 1 : tight;
		uint32_t cv;
		int32_t exit_point;
		const void *exit_addr;

		if (info->range.max < tight || info->range.min > tight - 1) {
			return;
		}
		cv = (uint32_t) ssa->vars[limit].var;
		exit_point = zend_jit_trace_get_exit_point(loop_opline, 0);
		exit_addr = zend_jit_trace_get_exit_addr(exit_point);
		if (!exit_addr) {
			return;
		}
		ir_GUARD(
			ir_LE(jit_Z_LVAL(jit, ZEND_ADDR_MEM_ZVAL(ZREG_FP, EX_NUM_TO_VAR(cv))), ir_CONST_LONG(guard_max)),
			ir_CONST_ADDR(exit_addr));
		if (info->range.max > tight - 1) {
			info->range.max = tight - 1;
		}
	}
}

static int zend_jit_ffi_hoist_loop(zend_jit_ctx *jit, const zend_op_array *op_array, zend_ssa *ssa, zend_jit_trace_rec *trace_buffer, const zend_op *loop_opline, zend_jit_ffi_info **ffi_info_ptr)
{
	zend_jit_trace_rec *p;
	zend_jit_ffi_info *ffi_info;
	uint32_t i;
	const uint32_t conflict = 1u << 2;

	if (!ssa || !ssa->vars || !ssa->var_info || !op_array) {
		return 1;
	}
	if (!*ffi_info_ptr) {
		*ffi_info_ptr = zend_arena_calloc(&CG(arena), ssa->vars_count, sizeof(zend_jit_ffi_info));
	}
	ffi_info = *ffi_info_ptr;

	for (p = trace_buffer + ZEND_JIT_TRACE_START_REC_SIZE; p->op != ZEND_JIT_TRACE_END; p++) {
		const zend_op *opline;
		const zend_jit_trace_rec *q;
		zend_ffi_type *type;
		uint32_t var;

		if (p->op != ZEND_JIT_TRACE_VM) {
			continue;
		}
		opline = p->opline;
		if (!opline || opline < op_array->opcodes || opline >= op_array->opcodes + op_array->last) {
			continue;
		}
		if (opline->op1_type != IS_CV) {
			continue;
		}
		q = p + 1;
		if (q->op == ZEND_JIT_TRACE_OP1_TYPE) {
			q++;
		}
		if (q->op != ZEND_JIT_TRACE_OP1_FFI_TYPE) {
			continue;
		}
		type = zend_jit_ffi_trace_type((zend_ffi_type *) q->ptr);
		if (!type || !(type->attr & ZEND_FFI_ATTR_PERSISTENT) || !type->guard_id) {
			continue;
		}
		var = EX_VAR_TO_NUM(opline->op1.var);
		if (var >= op_array->last_var || (int) var >= ssa->vars_count) {
			continue;
		}
		if (ssa->vars[var].definition >= 0
		 || ssa->vars[var].phi_use_chain
		 || ssa->vars[var].alias != NO_ALIAS) {
			continue;
		}
		if ((ssa->var_info[var].type & (MAY_BE_REF|MAY_BE_ANY|MAY_BE_UNDEF)) != MAY_BE_OBJECT) {
			continue;
		}
		if (ffi_info[var].info & conflict) {
			continue;
		}
		if (ffi_info[var].type && ffi_info[var].type != type) {
			ffi_info[var].type = NULL;
			ffi_info[var].info |= conflict;
			ffi_info[var].info &= ~FFI_TYPE_GUARD;
			continue;
		}
		ffi_info[var].type = type;
		ffi_info[var].info |= FFI_TYPE_GUARD;
	}

	for (i = 0; i < op_array->last_var && (int) i < ssa->vars_count; i++) {
		zend_jit_addr addr;
		ir_ref obj;

		if ((ffi_info[i].info & conflict) || !(ffi_info[i].info & FFI_TYPE_GUARD) || !ffi_info[i].type) {
			ffi_info[i].info &= ~conflict;
			continue;
		}
		addr = ZEND_ADDR_MEM_ZVAL(ZREG_FP, EX_NUM_TO_VAR(i));
		obj = zend_jit_ffi_guard(jit, loop_opline, ssa, (int) i, -1,
			ssa->var_info[i].type, addr, ffi_info[i].type, ffi_info);
		if (!obj) {
			return 0;
		}
		ffi_info[i].data_ptr = zend_jit_ffi_unbox_ptr(jit, ffi_info, (int) i, -1, obj);
	}
	zend_jit_ffi_hoist_index_bound(jit, op_array, ssa, trace_buffer, loop_opline);
	return 1;
}

static int zend_jit_ffi_symbols_guard(zend_jit_ctx       *jit,
                                      const zend_op      *opline,
                                      zend_ssa           *ssa,
                                      int                 use,
                                      int                 def,
                                      uint32_t            info,
                                      zend_jit_addr       addr,
                                      HashTable          *ffi_symbols,
                                      zend_jit_ffi_info  *ffi_info)
{
	ir_ref ref = IR_UNUSED;

	ZEND_ASSERT((info & (MAY_BE_GUARD|MAY_BE_REF|MAY_BE_ANY|MAY_BE_UNDEF)) == MAY_BE_OBJECT);

	if (ssa->var_info && use >= 0) {
		if (ssa->var_info[use].ce != zend_ffi_api->scope_ce) {
			ref = jit_Z_PTR(jit, addr);
			if (!zend_jit_class_guard(jit, opline, ref, zend_ffi_api->scope_ce)) {
				return 0;
			}
			ssa->var_info[use].type |= MAY_BE_CLASS_GUARD;
			ssa->var_info[use].ce = zend_ffi_api->scope_ce;
			ssa->var_info[use].is_instanceof = 0;
		}
		if (def >= 0) {
			ssa->var_info[def].type |= MAY_BE_CLASS_GUARD;
			ssa->var_info[def].ce = zend_ffi_api->scope_ce;
			ssa->var_info[def].is_instanceof = 0;
		}
	}

	if (ffi_info && use >= 0) {
		if (ffi_info[use].symbols != ffi_symbols
		  || (ffi_info[use].info & FFI_SYMBOLS_GUARD)) {
			if (!ref) {
				ref = jit_Z_PTR(jit, addr);
			}

			int32_t exit_point = zend_jit_trace_get_exit_point(opline, 0);
			const void *exit_addr = zend_jit_trace_get_exit_addr(exit_point);

			if (!exit_addr) {
				return 0;
			}

			ir_GUARD(ir_EQ(ir_LOAD_A(ir_ADD_OFFSET(ref, offsetof(zend_ffi, symbols))), ir_CONST_ADDR(ffi_symbols)),
				ir_CONST_ADDR(exit_addr));

			ffi_info[use].info &= ~FFI_SYMBOLS_GUARD;
			ffi_info[use].symbols = ffi_symbols;
		}
		if (def >= 0) {
			ffi_info[def].info &= ~FFI_SYMBOLS_GUARD;
			ffi_info[def].symbols = ffi_symbols;
		}
	}

	return 1;
}

static bool zend_jit_ffi_forward_cdata(const zend_op *opline, zend_ssa *ssa, const zend_ssa_op *ssa_op, zend_jit_trace_rec *trace_p, zend_ffi_type *type, ir_ref ptr, zend_jit_ffi_info *ffi_info);

static int zend_jit_ffi_fetch_dim(zend_jit_ctx       *jit,
                                  const zend_op      *opline,
                                  zend_ssa           *ssa,
                                  const zend_ssa_op  *ssa_op,
                                  uint32_t            op1_info,
                                  zend_jit_addr       op1_addr,
                                  bool                op1_indirect,
                                  bool                op1_avoid_refcounting,
                                  uint32_t            op2_info,
                                  zend_jit_addr       op2_addr,
                                  zend_ssa_range     *op2_range,
                                  uint32_t            res_info,
                                  zend_jit_addr       res_addr,
                                  zend_ffi_type      *op1_ffi_type,
                                  zend_jit_ffi_info  *ffi_info,
                                  zend_jit_trace_rec *trace_p)
{
	zend_ffi_type *el_type;
	ir_ref obj_ref;

	if (!op1_ffi_type
	 || (op1_ffi_type->kind != ZEND_FFI_TYPE_ARRAY && op1_ffi_type->kind != ZEND_FFI_TYPE_POINTER)
	 || (op1_ffi_type->kind == ZEND_FFI_TYPE_POINTER ? !op1_ffi_type->pointer.type : !op1_ffi_type->array.type)) {
		return 0;
	}
	el_type = ZEND_FFI_TYPE(op1_ffi_type->kind == ZEND_FFI_TYPE_POINTER
		? op1_ffi_type->pointer.type : op1_ffi_type->array.type);
	if (!el_type) {
		return 0;
	}

	obj_ref = zend_jit_ffi_guard(jit, opline, ssa, ssa_op->op1_use, -1, op1_info, op1_addr, op1_ffi_type, ffi_info);
	if (!obj_ref) {
		return 0;
	}

	if (!zend_jit_ffi_abc(jit, opline, op1_ffi_type, op2_info, op2_addr, op2_range)) {
		return 0;
	}

	ir_ref cdata_ref = zend_jit_ffi_unbox_ptr(jit, ffi_info, ssa_op->op1_use, -1, obj_ref);

	if (op1_ffi_type->kind == ZEND_FFI_TYPE_POINTER) {
		cdata_ref = ir_LOAD_A(cdata_ref);
	}

	ir_ref ptr = ir_ADD_A(cdata_ref, ir_MUL_L(jit_Z_LVAL(jit, op2_addr), ir_CONST_LONG(el_type->size)));

	if (zend_jit_ffi_forward_cdata(opline, ssa, ssa_op, trace_p, el_type, ptr, ffi_info)) {
		if (opline->opcode != ZEND_FETCH_LIST_R && !op1_avoid_refcounting && !op1_indirect) {
			if (opline->op1_type & (IS_TMP_VAR|IS_VAR)) {
				jit_FREE_OP(jit,  opline->op1_type, opline->op1, op1_info, opline);
			}
		}
		return 1;
	}

	if (opline->opcode == ZEND_FETCH_DIM_W || opline->opcode == ZEND_FETCH_DIM_RW) {
		jit_set_Z_PTR(jit, res_addr,
			ir_CALL_2(IR_ADDR, ir_CONST_FUNC(zend_ffi_api->cdata_create),
				ptr, ir_CONST_ADDR(el_type)));
		jit_set_Z_TYPE_INFO(jit, res_addr, IS_OBJECT_EX);
		ZEND_ASSERT(ssa_op->result_def >= 0);
		ssa->var_info[ssa_op->result_def].ce = zend_ffi_api->cdata_ce;
		ssa->var_info[ssa_op->result_def].is_instanceof = 0;
		ffi_info[ssa_op->result_def].type = el_type;
		ffi_info[ssa_op->result_def].info = 0;
	} else {
		if (!zend_jit_ffi_read(jit, ssa, ffi_info, el_type, ptr, res_addr, ssa_op->result_def)) {
			return 0;
		}
	}

	if (res_info & MAY_BE_GUARD) {
		// TODO: ???
		ssa->var_info[ssa_op->result_def].type &= ~MAY_BE_GUARD;
	}

	if (opline->opcode != ZEND_FETCH_LIST_R && !op1_avoid_refcounting && !op1_indirect) {
		if (opline->op1_type & (IS_TMP_VAR|IS_VAR)) {
			jit_FREE_OP(jit,  opline->op1_type, opline->op1, op1_info, opline);
		}
	}

	return 1;
}

static int zend_jit_ffi_write(zend_jit_ctx       *jit,
                              zend_ssa           *ssa,
                              zend_jit_ffi_info  *ffi_info,
                              zend_ffi_type      *ffi_type,
                              ir_ref              ptr,
                              uint32_t            val_info,
                              zend_jit_addr       val_addr,
                              zend_ffi_type      *val_ffi_type,
                              zend_jit_addr       res_addr,
                              int                 res_def)
{
	ir_ref ref = IR_UNUSED;
	zend_ffi_type_kind type_kind = ffi_type->kind;

	if (type_kind == ZEND_FFI_TYPE_ENUM) {
		type_kind = ffi_type->enumeration.kind;
	}
	switch (type_kind) {
		case ZEND_FFI_TYPE_FLOAT:
			if (val_info == MAY_BE_LONG) {
				ref = ir_INT2F(jit_Z_LVAL(jit, val_addr));
			} else if (val_info == MAY_BE_DOUBLE) {
				ref = ir_D2F(jit_Z_DVAL(jit, val_addr));
			} else if (val_ffi_type && val_ffi_type->kind == ffi_type->kind) {
				ref = ir_LOAD_F(jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr)));
			} else {
				return 0;
			}
			ir_STORE(ptr, ref);
			if (res_addr) {
				ref = ir_F2D(ref);
				jit_set_Z_DVAL(jit, res_addr, ref);
				if (Z_MODE(res_addr) != IS_REG) {
					jit_set_Z_TYPE_INFO(jit, res_addr, IS_DOUBLE);
				}
			}
			break;
		case ZEND_FFI_TYPE_DOUBLE:
			if (val_info == MAY_BE_LONG) {
				ref = ir_INT2D(jit_Z_LVAL(jit, val_addr));
			} else if (val_info == MAY_BE_DOUBLE) {
				ref = jit_Z_DVAL(jit, val_addr);
			} else if (val_ffi_type && val_ffi_type->kind == ffi_type->kind) {
				ref = ir_LOAD_D(jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr)));
			} else {
				return 0;
			}
			ir_STORE(ptr, ref);
			if (res_addr) {
				jit_set_Z_DVAL(jit, res_addr, ref);
				if (Z_MODE(res_addr) != IS_REG) {
					jit_set_Z_TYPE_INFO(jit, res_addr, IS_DOUBLE);
				}
			}
			break;
		case ZEND_FFI_TYPE_BOOL:
			if (val_info == MAY_BE_FALSE) {
				ir_STORE(ptr, IR_FALSE);
				if (res_addr) {
					jit_set_Z_TYPE_INFO(jit, res_addr, IS_FALSE);
				}
				return 1;
			} else if (val_info == MAY_BE_TRUE) {
				ir_STORE(ptr, IR_TRUE);
				if (res_addr) {
					jit_set_Z_TYPE_INFO(jit, res_addr, IS_TRUE);
				}
				return 1;
			} else  if (val_info == (MAY_BE_FALSE|MAY_BE_TRUE)) {
				if (res_addr) {
					ref = jit_Z_TYPE_INFO(jit, val_addr);
					jit_set_Z_TYPE_INFO_ex(jit, res_addr, ref);
					ref = ir_TRUNC_U8(ref);
				} else {
					ref = jit_Z_TYPE(jit, val_addr);
				}
				ir_STORE(ptr, ir_SUB_U8(ref, ir_CONST_U8(IS_FALSE)));
				return 1;
			}
			ZEND_FALLTHROUGH;
		case ZEND_FFI_TYPE_UINT8:
			if (val_info == MAY_BE_LONG) {
				ref = ir_TRUNC_U8(jit_Z_LVAL(jit, val_addr));
			} else if (val_ffi_type && val_ffi_type->kind == ffi_type->kind) {
				ref = ir_LOAD_U8(jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr)));
			} else {
				return 0;
			}
			ir_STORE(ptr, ref);
			if (res_addr) {
				ref = ir_ZEXT_L(ref);
				jit_set_Z_LVAL(jit, res_addr, ref);
				if (Z_MODE(res_addr) != IS_REG) {
					jit_set_Z_TYPE_INFO(jit, res_addr, IS_LONG);
				}
			}
			break;
		case ZEND_FFI_TYPE_CHAR:
			if ((val_info & (MAY_BE_GUARD|MAY_BE_REF|MAY_BE_ANY|MAY_BE_UNDEF)) == MAY_BE_STRING) {
				ir_ref str = jit_Z_PTR(jit, val_addr);

				// TODO: ZSTR_LEN() == 1 ???
				ref = ir_LOAD_C(ir_ADD_OFFSET(str, offsetof(zend_string, val)));
				ir_STORE(ptr, ref);
				if (res_addr) {
					ir_ref type_info = jit_Z_TYPE_INFO(jit, val_addr);
					ir_ref if_refcounted = ir_IF(ir_AND_U32(type_info, ir_CONST_U32(0xff00)));

					ir_IF_TRUE(if_refcounted);
					jit_GC_ADDREF(jit, str);
					ir_MERGE_WITH_EMPTY_FALSE(if_refcounted);
					jit_set_Z_PTR(jit, res_addr, str);
					jit_set_Z_TYPE_INFO_ex(jit, res_addr, type_info);
				}
				return 1;
			}
			ZEND_FALLTHROUGH;
		case ZEND_FFI_TYPE_SINT8:
			if (val_info == MAY_BE_LONG) {
				ref = ir_TRUNC_I8(jit_Z_LVAL(jit, val_addr));
			} else if (val_ffi_type && val_ffi_type->kind == ffi_type->kind) {
				ref = ir_LOAD_I8(jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr)));
			} else {
				return 0;
			}
			ir_STORE(ptr, ref);
			if (res_addr) {
				ref = ir_SEXT_L(ref);
				jit_set_Z_LVAL(jit, res_addr, ref);
				if (Z_MODE(res_addr) != IS_REG) {
					jit_set_Z_TYPE_INFO(jit, res_addr, IS_LONG);
				}
			}
			break;
		case ZEND_FFI_TYPE_UINT16:
			if (val_info == MAY_BE_LONG) {
				ref = ir_TRUNC_U16(jit_Z_LVAL(jit, val_addr));
			} else if (val_ffi_type && val_ffi_type->kind == ffi_type->kind) {
				ref = ir_LOAD_U16(jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr)));
			} else {
				return 0;
			}
			ir_STORE(ptr, ref);
			if (res_addr) {
				ref = ir_ZEXT_L(ref);
				jit_set_Z_LVAL(jit, res_addr, ref);
				if (Z_MODE(res_addr) != IS_REG) {
					jit_set_Z_TYPE_INFO(jit, res_addr, IS_LONG);
				}
			}
			break;
		case ZEND_FFI_TYPE_SINT16:
			if (val_info == MAY_BE_LONG) {
				ref = ir_TRUNC_I16(jit_Z_LVAL(jit, val_addr));
			} else if (val_ffi_type && val_ffi_type->kind == ffi_type->kind) {
				ref = ir_LOAD_I16(jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr)));
			} else {
				return 0;
			}
			ir_STORE(ptr, ref);
			if (res_addr) {
				ref = ir_SEXT_L(ref);
				jit_set_Z_LVAL(jit, res_addr, ref);
				if (Z_MODE(res_addr) != IS_REG) {
					jit_set_Z_TYPE_INFO(jit, res_addr, IS_LONG);
				}
			}
			break;
#ifdef ZEND_ENABLE_ZVAL_LONG64
		case ZEND_FFI_TYPE_UINT32:
			if (val_info == MAY_BE_LONG) {
				ref = ir_TRUNC_U32(jit_Z_LVAL(jit, val_addr));
			} else if (val_ffi_type && val_ffi_type->kind == ffi_type->kind) {
				ref = ir_LOAD_U32(jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr)));
			} else {
				return 0;
			}
			ir_STORE(ptr, ref);
			if (res_addr) {
				ref = ir_ZEXT_L(ref);
				jit_set_Z_LVAL(jit, res_addr, ref);
				if (Z_MODE(res_addr) != IS_REG) {
					jit_set_Z_TYPE_INFO(jit, res_addr, IS_LONG);
				}
			}
			break;
		case ZEND_FFI_TYPE_SINT32:
			if (val_info == MAY_BE_LONG) {
				ref = ir_TRUNC_I32(jit_Z_LVAL(jit, val_addr));
			} else if (val_ffi_type && val_ffi_type->kind == ffi_type->kind) {
				ref = ir_LOAD_I32(jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr)));
			} else {
				return 0;
			}
			ir_STORE(ptr, ref);
			if (res_addr) {
				ref = ir_SEXT_L(ref);
				jit_set_Z_LVAL(jit, res_addr, ref);
				if (Z_MODE(res_addr) != IS_REG) {
					jit_set_Z_TYPE_INFO(jit, res_addr, IS_LONG);
				}
			}
			break;
		case ZEND_FFI_TYPE_UINT64:
		case ZEND_FFI_TYPE_SINT64:
			if (val_info == MAY_BE_LONG) {
				ref = jit_Z_LVAL(jit, val_addr);
			} else if (val_ffi_type && val_ffi_type->kind == ffi_type->kind) {
				ref = ir_LOAD_I64(jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr)));
			} else {
				return 0;
			}
			ir_STORE(ptr, ref);
			if (res_addr) {
				jit_set_Z_LVAL(jit, res_addr, ref);
				if (Z_MODE(res_addr) != IS_REG) {
					jit_set_Z_TYPE_INFO(jit, res_addr, IS_LONG);
				}
			}
			break;
#else
		case ZEND_FFI_TYPE_UINT32:
		case ZEND_FFI_TYPE_SINT32:
			if (val_info == MAY_BE_LONG) {
				ref = jit_Z_LVAL(jit, val_addr);
			} else if (val_ffi_type && val_ffi_type->kind == ffi_type->kind) {
				ref = ir_LOAD_I32(jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr)));
			} else {
				return 0;
			}
			ir_STORE(ptr, ref);
			if (res_addr) {
				jit_set_Z_LVAL(jit, res_addr, ref);
				if (Z_MODE(res_addr) != IS_REG) {
					jit_set_Z_TYPE_INFO(jit, res_addr, IS_LONG);
				}
			}
			break;
#endif
		case ZEND_FFI_TYPE_POINTER:
			if (val_info == MAY_BE_NULL) {
				ref = IR_NULL;
			} else if (val_ffi_type
			 && val_ffi_type->kind == ZEND_FFI_TYPE_POINTER
			 && (val_ffi_type == ffi_type
			  || ZEND_FFI_TYPE(val_ffi_type->pointer.type) == ZEND_FFI_TYPE(ffi_type->pointer.type)
			  || ZEND_FFI_TYPE(val_ffi_type->pointer.type)->kind == ZEND_FFI_TYPE_VOID
			  || ZEND_FFI_TYPE(ffi_type->pointer.type)->kind == ZEND_FFI_TYPE_VOID
			  || zend_ffi_api->is_compatible_type(
					ZEND_FFI_TYPE(ffi_type->pointer.type),
					ZEND_FFI_TYPE(val_ffi_type->pointer.type)))) {
				ref = ir_LOAD_A(jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr)));
			} else if (val_ffi_type
			 && val_ffi_type->kind == ZEND_FFI_TYPE_ARRAY
			 && (ZEND_FFI_TYPE(val_ffi_type->array.type) == ZEND_FFI_TYPE(ffi_type->pointer.type)
			  || ZEND_FFI_TYPE(ffi_type->pointer.type)->kind == ZEND_FFI_TYPE_VOID
			  || zend_ffi_api->is_compatible_type(
					ZEND_FFI_TYPE(ffi_type->pointer.type),
					ZEND_FFI_TYPE(val_ffi_type->array.type)))) {
				ref = jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr));
			} else {
				return 0;
			}
			ir_STORE(ptr, ref);
			if (res_addr) {
				ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_ffi_ptr),
					jit_ZVAL_ADDR(jit, res_addr), ir_CONST_ADDR(ffi_type), ref);
				if (res_def >= 0) {
					ssa->var_info[res_def].ce = zend_ffi_api->cdata_ce;
					ssa->var_info[res_def].is_instanceof = 0;
					ffi_info[res_def].type = ffi_type;
					ffi_info[res_def].info = 0;
				}
			}
			break;
		default:
			if (val_ffi_type
			 && (val_ffi_type == ffi_type
			  || (zend_ffi_api->is_compatible_type(ffi_type, val_ffi_type)
			   && ffi_type->size == val_ffi_type->size))) {
				ref = jit_FFI_CDATA_PTR(jit, jit_Z_PTR(jit, val_addr));
				ir_CALL_3(IR_ADDR, ir_CONST_FUNC(memcpy), ptr, ref, ir_CONST_LONG(ffi_type->size));
				if (res_addr) {
					ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_ffi_obj),
						jit_ZVAL_ADDR(jit, res_addr), ir_CONST_ADDR(ffi_type), ref);
					if (res_def >= 0) {
						ssa->var_info[res_def].ce = zend_ffi_api->cdata_ce;
						ssa->var_info[res_def].is_instanceof = 0;
						ffi_info[res_def].type = ffi_type;
						ffi_info[res_def].info = 0;
					}
				}
				break;
			}
			return 0;
	}

	return 1;
}

static int zend_jit_ffi_assign_dim(zend_jit_ctx      *jit,
                                   const zend_op     *opline,
                                   zend_ssa          *ssa,
                                   const zend_ssa_op *ssa_op,
                                   uint32_t           op1_info,
                                   zend_jit_addr      op1_addr,
                                   bool               op1_indirect,
                                   uint32_t           op2_info,
                                   zend_jit_addr      op2_addr,
                                   zend_ssa_range    *op2_range,
                                   uint32_t           val_info,
                                   zend_jit_addr      val_addr,
                                   zend_jit_addr      val_def_addr,
                                   zend_jit_addr      res_addr,
                                   zend_ffi_type     *op1_ffi_type,
                                   zend_ffi_type     *val_ffi_type,
                                   zend_jit_ffi_info *ffi_info)
{
	zend_ffi_type *el_type = ZEND_FFI_TYPE(op1_ffi_type->kind == ZEND_FFI_TYPE_POINTER
		? op1_ffi_type->pointer.type : op1_ffi_type->array.type);
	ir_ref obj_ref;

	obj_ref = zend_jit_ffi_guard(jit, opline, ssa, ssa_op->op1_use, ssa_op->op1_def, op1_info, op1_addr, op1_ffi_type, ffi_info);
	if (!obj_ref) {
		return 0;
	}

	if (val_addr != val_def_addr && val_def_addr) {
		if (!zend_jit_update_regs(jit, (opline+1)->op1.var, val_addr, val_def_addr, val_info)) {
			return 0;
		}
		if (Z_MODE(val_def_addr) == IS_REG && Z_MODE(val_addr) != IS_REG) {
			val_addr = val_def_addr;
		}
	}

	if (!zend_jit_ffi_abc(jit, opline, op1_ffi_type, op2_info, op2_addr, op2_range)) {
		return 0;
	}

	ir_ref cdata_ref = zend_jit_ffi_unbox_ptr(jit, ffi_info, ssa_op->op1_use, ssa_op->op1_def, obj_ref);

	if (op1_ffi_type->kind == ZEND_FFI_TYPE_POINTER) {
		cdata_ref = ir_LOAD_A(cdata_ref);
	}

	ir_ref ptr = ir_ADD_A(cdata_ref, ir_MUL_L(jit_Z_LVAL(jit, op2_addr), ir_CONST_LONG(el_type->size)));

	ZEND_ASSERT(!res_addr || RETURN_VALUE_USED(opline));

	if (!zend_jit_ffi_write(jit, ssa, ffi_info, el_type, ptr, val_info, val_addr, val_ffi_type, res_addr, ssa_op->result_def)) {
		return 0;
	}

	jit_FREE_OP(jit, (opline+1)->op1_type, (opline+1)->op1, val_info, opline);

	if (!op1_indirect) {
		jit_FREE_OP(jit, opline->op1_type, opline->op1, op1_info, opline);
	}

	return 1;
}

static int zend_jit_ffi_assign_op_helper(zend_jit_ctx   *jit,
                                         const zend_op  *opline,
                                         uint8_t         opcode,
                                         zend_ffi_type  *el_type,
                                         ir_ref          op1,
                                         uint32_t        op2_info,
                                         zend_jit_addr   op2_addr)
{
	ir_op op;
	ir_type type;
	ir_ref op2;

	switch (opcode) {
		case ZEND_ADD:
			op = IR_ADD;
			break;
		case ZEND_SUB:
			op = IR_SUB;
			break;
		case ZEND_MUL:
			op = IR_MUL;
			break;
		case ZEND_BW_OR:
			op = IR_OR;
			break;
		case ZEND_BW_AND:
			op = IR_AND;
			break;
		case ZEND_BW_XOR:
			op = IR_XOR;
			break;
		case ZEND_SL:
			// TODO: negative shift
			op = IR_SHL;
			break;
		case ZEND_SR:
			// TODO: negative shift
			op = IR_SAR; /* TODO: SAR or SHR */
			break;
		case ZEND_MOD:
			// TODO: mod by zero and -1
			op = IR_MOD;
			break;
		default:
			ZEND_UNREACHABLE();
			return 0;
	}

	zend_ffi_type_kind type_kind = el_type->kind;

	if (type_kind == ZEND_FFI_TYPE_ENUM) {
		type_kind = el_type->enumeration.kind;
	}
	switch (type_kind) {
		case ZEND_FFI_TYPE_FLOAT:
			ZEND_ASSERT(op == IR_ADD || op == IR_SUB || op == IR_MUL);
			type = IR_FLOAT;
			if (op2_info == MAY_BE_LONG) {
				op2 = ir_INT2F(jit_Z_LVAL(jit, op2_addr));
			} else if (op2_info == MAY_BE_DOUBLE) {
				op2 = ir_D2F(jit_Z_DVAL(jit, op2_addr));
			} else {
				ZEND_UNREACHABLE();
				return 0;
			}
			break;
		case ZEND_FFI_TYPE_DOUBLE:
			ZEND_ASSERT(op == IR_ADD || op == IR_SUB || op == IR_MUL);
			type = IR_DOUBLE;
			if (op2_info == MAY_BE_LONG) {
				op2 = ir_INT2D(jit_Z_LVAL(jit, op2_addr));
			} else if (op2_info == MAY_BE_DOUBLE) {
				op2 = jit_Z_DVAL(jit, op2_addr);
			} else {
				ZEND_UNREACHABLE();
				return 0;
			}
			break;
		case ZEND_FFI_TYPE_BOOL:
			type = IR_U8;
			ZEND_ASSERT(opcode == ZEND_BW_AND || opcode == ZEND_BW_OR);
			if (op2_info == MAY_BE_LONG) {
				op2 = ir_TRUNC_U8(jit_Z_LVAL(jit, op2_addr));
			} else {
				ZEND_UNREACHABLE();
				return 0;
			}
			break;
		case ZEND_FFI_TYPE_UINT8:
			type = IR_U8;
			if (op2_info == MAY_BE_LONG) {
				op2 = ir_TRUNC_U8(jit_Z_LVAL(jit, op2_addr));
			} else {
				ZEND_UNREACHABLE();
				return 0;
			}
			break;
		case ZEND_FFI_TYPE_SINT8:
		case ZEND_FFI_TYPE_CHAR:
			type = IR_I8;
			if (op2_info == MAY_BE_LONG) {
				op2 = ir_TRUNC_I8(jit_Z_LVAL(jit, op2_addr));
			} else {
				ZEND_UNREACHABLE();
				return 0;
			}
			break;
		case ZEND_FFI_TYPE_UINT16:
			type = IR_U16;
			if (op2_info == MAY_BE_LONG) {
				op2 = ir_TRUNC_U16(jit_Z_LVAL(jit, op2_addr));
			} else {
				ZEND_UNREACHABLE();
				return 0;
			}
			break;
		case ZEND_FFI_TYPE_SINT16:
			type = IR_I16;
			if (op2_info == MAY_BE_LONG) {
				op2 = ir_TRUNC_I16(jit_Z_LVAL(jit, op2_addr));
			} else {
				ZEND_UNREACHABLE();
				return 0;
			}
			break;
#ifdef ZEND_ENABLE_ZVAL_LONG64
		case ZEND_FFI_TYPE_UINT32:
			type = IR_U32;
			if (op2_info == MAY_BE_LONG) {
				op2 = ir_TRUNC_U32(jit_Z_LVAL(jit, op2_addr));
			} else {
				ZEND_UNREACHABLE();
				return 0;
			}
			break;
		case ZEND_FFI_TYPE_SINT32:
			type = IR_I32;
			if (op2_info == MAY_BE_LONG) {
				op2 = ir_TRUNC_I32(jit_Z_LVAL(jit, op2_addr));
			} else {
				ZEND_UNREACHABLE();
				return 0;
			}
			break;
		case ZEND_FFI_TYPE_UINT64:
		case ZEND_FFI_TYPE_SINT64:
			type = IR_I64;
			if (op2_info == MAY_BE_LONG) {
				op2 = jit_Z_LVAL(jit, op2_addr);
			} else {
				ZEND_UNREACHABLE();
				return 0;
			}
			break;
#else
		case ZEND_FFI_TYPE_UINT32:
		case ZEND_FFI_TYPE_SINT32:
			type = IR_I32;
			if (op2_info == MAY_BE_LONG) {
				op2 = jit_Z_LVAL(jit, op2_addr);
			} else {
				ZEND_UNREACHABLE();
				return 0;
			}
			break;
#endif
		case ZEND_FFI_TYPE_POINTER:
			ZEND_ASSERT(opcode == ZEND_ADD || opcode == ZEND_SUB);
			ZEND_ASSERT(ZEND_FFI_TYPE(el_type->pointer.type)->size != 0);
			type = IR_ADDR;
			if (op2_info == MAY_BE_LONG) {
				op2 = ir_MUL_A(jit_Z_LVAL(jit, op2_addr), ir_CONST_LONG(ZEND_FFI_TYPE(el_type->pointer.type)->size));
			} else {
				ZEND_UNREACHABLE();
				return 0;
			}
			break;
		default:
			ZEND_UNREACHABLE();
			return 0;
	}

	ir_STORE(op1, ir_BINARY_OP(op, type, ir_LOAD(type, op1), op2));

	return 1;
}

static int zend_jit_ffi_assign_dim_op(zend_jit_ctx      *jit,
                                      const zend_op     *opline,
                                      zend_ssa          *ssa,
                                      const zend_ssa_op *ssa_op,
                                      uint32_t           op1_info,
                                      uint32_t           op1_def_info,
                                      zend_jit_addr      op1_addr,
                                      bool               op1_indirect,
                                      uint32_t           op2_info,
                                      zend_jit_addr      op2_addr,
                                      zend_ssa_range    *op2_range,
                                      uint32_t           op1_data_info,
                                      zend_jit_addr      op3_addr,
                                      zend_ssa_range    *op1_data_range,
                                      zend_ffi_type     *op1_ffi_type,
                                      zend_jit_ffi_info *ffi_info)
{
	zend_ffi_type *el_type = ZEND_FFI_TYPE(op1_ffi_type->kind == ZEND_FFI_TYPE_POINTER
		? op1_ffi_type->pointer.type : op1_ffi_type->array.type);
	ir_ref obj_ref;

	obj_ref = zend_jit_ffi_guard(jit, opline, ssa, ssa_op->op1_use, ssa_op->op1_def, op1_info, op1_addr, op1_ffi_type, ffi_info);
	if (!obj_ref) {
		return 0;
	}

	if (!zend_jit_ffi_abc(jit, opline, op1_ffi_type, op2_info, op2_addr, op2_range)) {
		return 0;
	}

	ir_ref cdata_ref = zend_jit_ffi_unbox_ptr(jit, ffi_info, ssa_op->op1_use, ssa_op->op1_def, obj_ref);

	if (op1_ffi_type->kind == ZEND_FFI_TYPE_POINTER) {
		cdata_ref = ir_LOAD_A(cdata_ref);
	}

	ir_ref ptr = ir_ADD_A(cdata_ref, ir_MUL_L(jit_Z_LVAL(jit, op2_addr), ir_CONST_LONG(el_type->size)));

	if (!zend_jit_ffi_assign_op_helper(jit, opline, opline->extended_value,
			el_type, ptr, op1_data_info, op3_addr)) {
		return 0;
	}

	jit_FREE_OP(jit, (opline+1)->op1_type, (opline+1)->op1, op1_data_info, opline);

	if (!op1_indirect) {
		jit_FREE_OP(jit, opline->op1_type, opline->op1, op1_info, opline);
	}

	return 1;
}

/* True when the following dim access cannot side-exit, so the field CData does not have to exist. */
static bool zend_jit_ffi_dim_proven(const zend_op *dim_opline, const zend_ssa *ssa, const zend_ssa_op *dim_ssa, zend_ffi_type *type)
{
	bool unbounded;

	if (type->kind == ZEND_FFI_TYPE_POINTER) {
		return true;
	}
	if (type->kind != ZEND_FFI_TYPE_ARRAY) {
		return false;
	}
	unbounded = (type->attr & (ZEND_FFI_ATTR_VLA|ZEND_FFI_ATTR_INCOMPLETE_ARRAY))
		|| type->array.length == 0;
	if (dim_opline->op2_type == IS_CONST) {
		zval *zv = RT_CONSTANT(dim_opline, dim_opline->op2);

		if (Z_TYPE_P(zv) != IS_LONG || Z_LVAL_P(zv) < 0) {
			return false;
		}
		return unbounded || Z_LVAL_P(zv) < type->array.length;
	}
	if (!dim_ssa || dim_ssa->op2_use < 0 || dim_ssa->op2_use >= ssa->vars_count || !ssa->var_info) {
		return false;
	}
	{
		zend_ssa_var_info *info = &ssa->var_info[dim_ssa->op2_use];

		if (!info->has_range || info->range.min < 0 || info->range.underflow || info->range.overflow) {
			return false;
		}
		return unbounded || info->range.max < type->array.length;
	}
}

/* The result is a temporary read by the next opcode and by nothing else. */
static bool zend_jit_ffi_result_is_forwardable(const zend_op *opline, const zend_ssa *ssa, const zend_ssa_op *ssa_op)
{
	int def, idx, next;

	if (opline->result_type == IS_CV || opline->result_type == IS_UNUSED) {
		return false;
	}
	if (opline->opcode != ZEND_FETCH_OBJ_R && opline->opcode != ZEND_FETCH_OBJ_IS
	 && opline->opcode != ZEND_FETCH_DIM_R && opline->opcode != ZEND_FETCH_DIM_IS) {
		return false;
	}
	def = ssa_op->result_def;
	if (!ssa->ops || def < 0 || !ssa->vars || ssa->vars[def].phi_use_chain) {
		return false;
	}
	idx = (int) (ssa_op - ssa->ops);
	next = idx + zend_jit_ffi_trace_op_len(opline);
	if (ssa->vars[def].use_chain != next) {
		return false;
	}
	if (ssa->ops[next].op1_use != def || ssa->ops[next].op1_use_chain != -1 || ssa->ops[next].op2_use == def) {
		return false;
	}
	return true;
}

/* Hand the address to the next fetch instead of allocating a CData that would be unboxed immediately. */
static bool zend_jit_ffi_forward_cdata(const zend_op *opline, zend_ssa *ssa, const zend_ssa_op *ssa_op, zend_jit_trace_rec *trace_p, zend_ffi_type *type, ir_ref ptr, zend_jit_ffi_info *ffi_info)
{
	zend_jit_trace_rec *next, *meta;
	const zend_op *nop;
	zend_ffi_type *recorded = NULL;
	int def;

	if (!trace_p || !ffi_info || !type || !zend_jit_ffi_result_is_forwardable(opline, ssa, ssa_op)) {
		return false;
	}
	if (type->kind != ZEND_FFI_TYPE_ARRAY
	 && type->kind != ZEND_FFI_TYPE_STRUCT
	 && type->kind != ZEND_FFI_TYPE_POINTER) {
		return false;
	}
	if (type->kind == ZEND_FFI_TYPE_POINTER
	 && (type->attr & ZEND_FFI_ATTR_CONST)
	 && type->pointer.type
	 && ZEND_FFI_TYPE(type->pointer.type)->kind == ZEND_FFI_TYPE_CHAR) {
		return false;
	}

	next = zend_jit_ffi_skip_meta(trace_p + 1);
	if (next->op != ZEND_JIT_TRACE_VM || !next->opline) {
		return false;
	}
	nop = next->opline;
	if (nop->op1_type != opline->result_type || nop->op1.var != opline->result.var) {
		return false;
	}
	for (meta = next + 1;
		meta->op == ZEND_JIT_TRACE_OP1_TYPE
		|| meta->op == ZEND_JIT_TRACE_OP2_TYPE
		|| meta->op == ZEND_JIT_TRACE_OP3_TYPE
		|| meta->op == ZEND_JIT_TRACE_VAL_INFO
		|| meta->op == ZEND_JIT_TRACE_OP1_FFI_TYPE
		|| meta->op == ZEND_JIT_TRACE_OP2_FFI_TYPE
		|| meta->op == ZEND_JIT_TRACE_OP3_FFI_TYPE
		|| meta->op == ZEND_JIT_TRACE_OP1_FFI_SYMBOLS;
		meta++) {
		if (meta->op == ZEND_JIT_TRACE_OP1_FFI_TYPE && meta->ptr) {
			recorded = ZEND_FFI_TYPE((zend_ffi_type *) meta->ptr);
		}
	}
	if (recorded != type) {
		return false;
	}

	if (nop->opcode == ZEND_FETCH_OBJ_R || nop->opcode == ZEND_FETCH_OBJ_IS) {
		zend_ffi_field *field;
		zend_ffi_type *field_type;

		if (type->kind != ZEND_FFI_TYPE_STRUCT || nop->op2_type != IS_CONST) {
			return false;
		}
		if (Z_TYPE_P(RT_CONSTANT(nop, nop->op2)) != IS_STRING
		 || Z_STRVAL_P(RT_CONSTANT(nop, nop->op2))[0] == '\0') {
			return false;
		}
		field = zend_hash_find_ptr(&type->record.fields, Z_STR_P(RT_CONSTANT(nop, nop->op2)));
		if (!field || field->bits) {
			return false;
		}
		field_type = ZEND_FFI_TYPE(field->type);
		if (!field_type || field_type->kind == ZEND_FFI_TYPE_VOID || !zend_jit_ffi_supported_type(field_type)) {
			return false;
		}
	} else if (nop->opcode == ZEND_FETCH_DIM_R || nop->opcode == ZEND_FETCH_DIM_IS) {
		zend_ffi_type *el;
		uint8_t index_type;
		int next_idx;

		if (type->kind != ZEND_FFI_TYPE_ARRAY && type->kind != ZEND_FFI_TYPE_POINTER) {
			return false;
		}
		el = ZEND_FFI_TYPE(type->kind == ZEND_FFI_TYPE_POINTER ? type->pointer.type : type->array.type);
		if (!el || el->kind == ZEND_FFI_TYPE_VOID || !zend_jit_ffi_supported_type(el)) {
			return false;
		}
		index_type = next->op2_type & ~(IS_TRACE_REFERENCE|IS_TRACE_INDIRECT|IS_TRACE_PACKED);
		if (index_type != IS_LONG && !(index_type == IS_UNKNOWN && nop->op2_type == IS_CONST)) {
			return false;
		}
		next_idx = (int) (ssa_op - ssa->ops) + zend_jit_ffi_trace_op_len(opline);
		if (!zend_jit_ffi_dim_proven(nop, ssa, ssa->ops + next_idx, type)) {
			return false;
		}
	} else {
		return false;
	}

	def = ssa_op->result_def;
	ffi_info[def].type = type;
	ffi_info[def].data_ptr = ptr;
	ffi_info[def].info = FFI_UNBOXED;
	ssa->var_info[def].avoid_refcounting = 1;
	ssa->var_info[def].ce = zend_ffi_api->cdata_ce;
	ssa->var_info[def].is_instanceof = 0;
	ssa->var_info[def].type &= ~MAY_BE_GUARD;
	return true;
}

static int zend_jit_ffi_fetch_obj(zend_jit_ctx        *jit,
                                  const zend_op       *opline,
                                  const zend_op_array *op_array,
                                  zend_ssa            *ssa,
                                  const zend_ssa_op   *ssa_op,
                                  uint32_t             op1_info,
                                  zend_jit_addr        op1_addr,
                                  bool                 op1_indirect,
                                  bool                 op1_avoid_refcounting,
                                  zend_ffi_field      *field,
                                  zend_jit_addr        res_addr,
                                  zend_ffi_type       *op1_ffi_type,
                                  zend_jit_ffi_info   *ffi_info,
                                  zend_jit_trace_rec  *trace_p)
{
	uint32_t res_info = RES_INFO();
	zend_ffi_type *field_type = ZEND_FFI_TYPE(field->type);
	ir_ref obj_ref;

	obj_ref = zend_jit_ffi_guard(jit, opline, ssa, ssa_op->op1_use, -1, op1_info, op1_addr, op1_ffi_type, ffi_info);
	if (!obj_ref) {
		return 0;
	}

	ir_ref cdata_ref = zend_jit_ffi_unbox_ptr(jit, ffi_info, ssa_op->op1_use, ssa_op->op1_def, obj_ref);
	ir_ref ptr = ir_ADD_A(cdata_ref, ir_CONST_LONG(field->offset));

	if (!zend_jit_ffi_forward_cdata(opline, ssa, ssa_op, trace_p, field_type, ptr, ffi_info)) {
		if (opline->opcode == ZEND_FETCH_OBJ_W) {
			jit_set_Z_PTR(jit, res_addr,
				ir_CALL_2(IR_ADDR, ir_CONST_FUNC(zend_ffi_api->cdata_create),
					ptr, ir_CONST_ADDR(field_type)));
			jit_set_Z_TYPE_INFO(jit, res_addr, IS_OBJECT_EX);
			ZEND_ASSERT(ssa_op->result_def >= 0);
			ssa->var_info[ssa_op->result_def].ce = zend_ffi_api->cdata_ce;
			ssa->var_info[ssa_op->result_def].is_instanceof = 0;
			ffi_info[ssa_op->result_def].type = field_type;
			ffi_info[ssa_op->result_def].info = 0;
		} else if (!zend_jit_ffi_read(jit, ssa, ffi_info, field_type, ptr, res_addr, ssa_op->result_def)) {
			return 0;
		}
	}

	if (res_info & MAY_BE_GUARD) {
		// TODO: ???
		ssa->var_info[ssa_op->result_def].type &= ~MAY_BE_GUARD;
	}

	if (!op1_avoid_refcounting && !op1_indirect) {
		if (opline->op1_type & (IS_TMP_VAR|IS_VAR)) {
			jit_FREE_OP(jit,  opline->op1_type, opline->op1, op1_info, opline);
		}
	}

	return 1;
}

static int zend_jit_ffi_fetch_val(zend_jit_ctx        *jit,
                                  const zend_op       *opline,
                                  const zend_op_array *op_array,
                                  zend_ssa            *ssa,
                                  const zend_ssa_op   *ssa_op,
                                  uint32_t             op1_info,
                                  zend_jit_addr        op1_addr,
                                  bool                 op1_indirect,
                                  bool                 op1_avoid_refcounting,
                                  zend_jit_addr        res_addr,
                                  zend_ffi_type       *op1_ffi_type,
                                  zend_jit_ffi_info   *ffi_info)
{
	uint32_t res_info = RES_INFO();
	ir_ref obj_ref;

	obj_ref = zend_jit_ffi_guard(jit, opline, ssa, ssa_op->op1_use, -1, op1_info, op1_addr, op1_ffi_type, ffi_info);
	if (!obj_ref) {
		return 0;
	}

	ir_ref ptr = zend_jit_ffi_unbox_ptr(jit, ffi_info, ssa_op->op1_use, ssa_op->op1_def, obj_ref);

	if (opline->opcode == ZEND_FETCH_OBJ_W) {
		jit_set_Z_PTR(jit, res_addr,
			ir_CALL_2(IR_ADDR, ir_CONST_FUNC(zend_ffi_api->cdata_create),
				ptr, ir_CONST_ADDR(op1_ffi_type)));
		jit_set_Z_TYPE_INFO(jit, res_addr, IS_OBJECT_EX);
		ZEND_ASSERT(ssa_op->result_def >= 0);
		ssa->var_info[ssa_op->result_def].ce = zend_ffi_api->cdata_ce;
		ssa->var_info[ssa_op->result_def].is_instanceof = 0;
		ffi_info[ssa_op->result_def].type = op1_ffi_type;
		ffi_info[ssa_op->result_def].info = 0;
	} else {
		if (!zend_jit_ffi_read(jit, ssa, ffi_info, op1_ffi_type, ptr, res_addr, ssa_op->result_def)) {
			return 0;
		}
	}

	if (res_info & MAY_BE_GUARD) {
		// TODO: ???
		ssa->var_info[ssa_op->result_def].type &= ~MAY_BE_GUARD;
	}

	if (!op1_avoid_refcounting && !op1_indirect) {
		if (opline->op1_type & (IS_TMP_VAR|IS_VAR)) {
			jit_FREE_OP(jit,  opline->op1_type, opline->op1, op1_info, opline);
		}
	}

	return 1;
}

static int zend_jit_ffi_fetch_sym(zend_jit_ctx        *jit,
                                  const zend_op       *opline,
                                  const zend_op_array *op_array,
                                  zend_ssa            *ssa,
                                  const zend_ssa_op   *ssa_op,
                                  uint32_t             op1_info,
                                  zend_jit_addr        op1_addr,
                                  bool                 op1_indirect,
                                  bool                 op1_avoid_refcounting,
                                  zend_ffi_symbol     *sym,
                                  zend_jit_addr        res_addr,
                                  HashTable           *op1_ffi_symbols,
                                  zend_jit_ffi_info   *ffi_info)
{
	uint32_t res_info = RES_INFO();
	zend_ffi_type *sym_type = ZEND_FFI_TYPE(sym->type);

	if (!zend_jit_ffi_symbols_guard(jit, opline, ssa, ssa_op->op1_use, -1, op1_info, op1_addr, op1_ffi_symbols, ffi_info)) {
		return 0;
	}

	ir_ref ptr = ir_CONST_ADDR(sym->addr);

	if (opline->opcode == ZEND_FETCH_OBJ_W) {
		jit_set_Z_PTR(jit, res_addr,
			ir_CALL_2(IR_ADDR, ir_CONST_FUNC(zend_ffi_api->cdata_create),
				ptr, ir_CONST_ADDR(sym_type)));
		jit_set_Z_TYPE_INFO(jit, res_addr, IS_OBJECT_EX);
		ZEND_ASSERT(ssa_op->result_def >= 0);
		ssa->var_info[ssa_op->result_def].ce = zend_ffi_api->cdata_ce;
		ssa->var_info[ssa_op->result_def].is_instanceof = 0;
		ffi_info[ssa_op->result_def].type = sym_type;
		ffi_info[ssa_op->result_def].info = 0;
	} else {
		if (!zend_jit_ffi_read(jit, ssa, ffi_info, sym_type, ptr, res_addr, ssa_op->result_def)) {
			return 0;
		}
	}

	if (res_info & MAY_BE_GUARD) {
		// TODO: ???
		ssa->var_info[ssa_op->result_def].type &= ~MAY_BE_GUARD;
	}

	if (!op1_avoid_refcounting && !op1_indirect) {
		if (opline->op1_type & (IS_TMP_VAR|IS_VAR)) {
			jit_FREE_OP(jit,  opline->op1_type, opline->op1, op1_info, opline);
		}
	}

	return 1;
}

static int zend_jit_ffi_assign_obj(zend_jit_ctx        *jit,
                                   const zend_op       *opline,
                                   const zend_op_array *op_array,
                                   zend_ssa            *ssa,
                                   const zend_ssa_op   *ssa_op,
                                   uint32_t             op1_info,
                                   zend_jit_addr        op1_addr,
                                   bool                 op1_indirect,
                                   zend_ffi_field      *field,
                                   uint32_t             val_info,
                                   zend_jit_addr        val_addr,
                                   zend_jit_addr        val_def_addr,
                                   zend_jit_addr        res_addr,
                                   zend_ffi_type       *op1_ffi_type,
                                   zend_ffi_type       *val_ffi_type,
                                   zend_jit_ffi_info   *ffi_info)
{
	zend_ffi_type *field_type = ZEND_FFI_TYPE(field->type);
	ir_ref obj_ref;

	obj_ref = zend_jit_ffi_guard(jit, opline, ssa, ssa_op->op1_use, ssa_op->op1_def, op1_info, op1_addr, op1_ffi_type, ffi_info);
	if (!obj_ref) {
		return 0;
	}

	if (val_addr != val_def_addr && val_def_addr) {
		if (!zend_jit_update_regs(jit, (opline+1)->op1.var, val_addr, val_def_addr, val_info)) {
			return 0;
		}
		if (Z_MODE(val_def_addr) == IS_REG && Z_MODE(val_addr) != IS_REG) {
			val_addr = val_def_addr;
		}
	}

	ir_ref cdata_ref = zend_jit_ffi_unbox_ptr(jit, ffi_info, ssa_op->op1_use, ssa_op->op1_def, obj_ref);
	ir_ref ptr = ir_ADD_A(cdata_ref, ir_CONST_LONG(field->offset));

	ZEND_ASSERT(!res_addr || RETURN_VALUE_USED(opline));

	if (!zend_jit_ffi_write(jit, ssa, ffi_info, field_type, ptr, val_info, val_addr, val_ffi_type, res_addr, ssa_op->result_def)) {
		return 0;
	}

	jit_FREE_OP(jit, (opline+1)->op1_type, (opline+1)->op1, val_info, opline);

	if (!op1_indirect) {
		jit_FREE_OP(jit, opline->op1_type, opline->op1, op1_info, opline);
	}

	return 1;
}

static int zend_jit_ffi_assign_val(zend_jit_ctx        *jit,
                                   const zend_op       *opline,
                                   const zend_op_array *op_array,
                                   zend_ssa            *ssa,
                                   const zend_ssa_op   *ssa_op,
                                   uint32_t             op1_info,
                                   zend_jit_addr        op1_addr,
                                   bool                 op1_indirect,
                                   uint32_t             val_info,
                                   zend_jit_addr        val_addr,
                                   zend_jit_addr        val_def_addr,
                                   zend_jit_addr        res_addr,
                                   zend_ffi_type       *op1_ffi_type,
                                   zend_ffi_type       *val_ffi_type,
                                   zend_jit_ffi_info   *ffi_info)
{
	ir_ref obj_ref;

	obj_ref = zend_jit_ffi_guard(jit, opline, ssa, ssa_op->op1_use, ssa_op->op1_def, op1_info, op1_addr, op1_ffi_type, ffi_info);
	if (!obj_ref) {
		return 0;
	}

	if (val_addr != val_def_addr && val_def_addr) {
		if (!zend_jit_update_regs(jit, (opline+1)->op1.var, val_addr, val_def_addr, val_info)) {
			return 0;
		}
		if (Z_MODE(val_def_addr) == IS_REG && Z_MODE(val_addr) != IS_REG) {
			val_addr = val_def_addr;
		}
	}

	ir_ref ptr = zend_jit_ffi_unbox_ptr(jit, ffi_info, ssa_op->op1_use, ssa_op->op1_def, obj_ref);

	ZEND_ASSERT(!res_addr || RETURN_VALUE_USED(opline));

	if (!zend_jit_ffi_write(jit, ssa, ffi_info, op1_ffi_type, ptr, val_info, val_addr, val_ffi_type, res_addr, ssa_op->result_def)) {
		return 0;
	}

	jit_FREE_OP(jit, (opline+1)->op1_type, (opline+1)->op1, val_info, opline);

	if (!op1_indirect) {
		jit_FREE_OP(jit, opline->op1_type, opline->op1, op1_info, opline);
	}

	return 1;
}

static int zend_jit_ffi_assign_sym(zend_jit_ctx        *jit,
                                   const zend_op       *opline,
                                   const zend_op_array *op_array,
                                   zend_ssa            *ssa,
                                   const zend_ssa_op   *ssa_op,
                                   uint32_t             op1_info,
                                   zend_jit_addr        op1_addr,
                                   bool                 op1_indirect,
                                   zend_ffi_symbol     *sym,
                                   uint32_t             val_info,
                                   zend_jit_addr        val_addr,
                                   zend_jit_addr        val_def_addr,
                                   zend_jit_addr        res_addr,
                                   HashTable           *op1_ffi_symbols,
                                   zend_ffi_type       *val_ffi_type,
                                   zend_jit_ffi_info   *ffi_info)
{
	zend_ffi_type *sym_type = ZEND_FFI_TYPE(sym->type);

	if (!zend_jit_ffi_symbols_guard(jit, opline, ssa, ssa_op->op1_use, ssa_op->op1_def, op1_info, op1_addr, op1_ffi_symbols, ffi_info)) {
		return 0;
	}

	if (val_addr != val_def_addr && val_def_addr) {
		if (!zend_jit_update_regs(jit, (opline+1)->op1.var, val_addr, val_def_addr, val_info)) {
			return 0;
		}
		if (Z_MODE(val_def_addr) == IS_REG && Z_MODE(val_addr) != IS_REG) {
			val_addr = val_def_addr;
		}
	}

	ZEND_ASSERT(!res_addr || RETURN_VALUE_USED(opline));

	ir_ref ptr = ir_CONST_ADDR(sym->addr);
	if (!zend_jit_ffi_write(jit, ssa, ffi_info, sym_type, ptr, val_info, val_addr, val_ffi_type, res_addr, ssa_op->result_def)) {
		return 0;
	}

	jit_FREE_OP(jit, (opline+1)->op1_type, (opline+1)->op1, val_info, opline);

	if (!op1_indirect) {
		jit_FREE_OP(jit, opline->op1_type, opline->op1, op1_info, opline);
	}

	return 1;
}

static int zend_jit_ffi_assign_obj_op(zend_jit_ctx        *jit,
                                      const zend_op       *opline,
                                      const zend_op_array *op_array,
                                      zend_ssa            *ssa,
                                      const zend_ssa_op   *ssa_op,
                                      uint32_t             op1_info,
                                      zend_jit_addr        op1_addr,
                                      bool                 op1_indirect,
                                      zend_ffi_field      *field,
                                      uint32_t             val_info,
                                      zend_jit_addr        val_addr,
                                      zend_ffi_type       *op1_ffi_type,
                                      zend_jit_ffi_info   *ffi_info)
{
	zend_ffi_type *field_type = ZEND_FFI_TYPE(field->type);
	ir_ref obj_ref;

	obj_ref = zend_jit_ffi_guard(jit, opline, ssa, ssa_op->op1_use, ssa_op->op1_def, op1_info, op1_addr, op1_ffi_type, ffi_info);
	if (!obj_ref) {
		return 0;
	}

	ir_ref cdata_ref = zend_jit_ffi_unbox_ptr(jit, ffi_info, ssa_op->op1_use, ssa_op->op1_def, obj_ref);
	ir_ref ptr = ir_ADD_A(cdata_ref, ir_CONST_LONG(field->offset));

	if (!zend_jit_ffi_assign_op_helper(jit, opline, opline->extended_value,
			field_type, ptr, val_info, val_addr)) {
		return 0;
	}

	jit_FREE_OP(jit, (opline+1)->op1_type, (opline+1)->op1, val_info, opline);

	if (!op1_indirect) {
		jit_FREE_OP(jit, opline->op1_type, opline->op1, op1_info, opline);
	}

	return 1;
}

static int zend_jit_ffi_assign_val_op(zend_jit_ctx        *jit,
                                      const zend_op       *opline,
                                      const zend_op_array *op_array,
                                      zend_ssa            *ssa,
                                      const zend_ssa_op   *ssa_op,
                                      uint32_t             op1_info,
                                      zend_jit_addr        op1_addr,
                                      bool                 op1_indirect,
                                      uint32_t             val_info,
                                      zend_jit_addr        val_addr,
                                      zend_ffi_type       *op1_ffi_type,
                                      zend_jit_ffi_info   *ffi_info)
{
	ir_ref obj_ref;

	obj_ref = zend_jit_ffi_guard(jit, opline, ssa, ssa_op->op1_use, ssa_op->op1_def, op1_info, op1_addr, op1_ffi_type, ffi_info);
	if (!obj_ref) {
		return 0;
	}

	ir_ref ptr = zend_jit_ffi_unbox_ptr(jit, ffi_info, ssa_op->op1_use, ssa_op->op1_def, obj_ref);

	if (!zend_jit_ffi_assign_op_helper(jit, opline, opline->extended_value,
			op1_ffi_type, ptr, val_info, val_addr)) {
		return 0;
	}

	jit_FREE_OP(jit, (opline+1)->op1_type, (opline+1)->op1, val_info, opline);

	if (!op1_indirect) {
		jit_FREE_OP(jit, opline->op1_type, opline->op1, op1_info, opline);
	}

	return 1;
}

static int zend_jit_ffi_assign_sym_op(zend_jit_ctx        *jit,
                                      const zend_op       *opline,
                                      const zend_op_array *op_array,
                                      zend_ssa            *ssa,
                                      const zend_ssa_op   *ssa_op,
                                      uint32_t             op1_info,
                                      zend_jit_addr        op1_addr,
                                      bool                 op1_indirect,
                                      zend_ffi_symbol     *sym,
                                      uint32_t             val_info,
                                      zend_jit_addr        val_addr,
                                      HashTable           *op1_ffi_symbols,
                                      zend_jit_ffi_info   *ffi_info)
{
	zend_ffi_type *sym_type = ZEND_FFI_TYPE(sym->type);

	if (!zend_jit_ffi_symbols_guard(jit, opline, ssa, ssa_op->op1_use, ssa_op->op1_def, op1_info, op1_addr, op1_ffi_symbols, ffi_info)) {
		return 0;
	}

	ir_ref ptr = ir_CONST_ADDR(sym->addr);
	if (!zend_jit_ffi_assign_op_helper(jit, opline, opline->extended_value,
			sym_type, ptr, val_info, val_addr)) {
		return 0;
	}

	jit_FREE_OP(jit, (opline+1)->op1_type, (opline+1)->op1, val_info, opline);

	if (!op1_indirect) {
		jit_FREE_OP(jit, opline->op1_type, opline->op1, op1_info, opline);
	}

	return 1;
}

static int zend_jit_ffi_incdec_helper(zend_jit_ctx   *jit,
                                      const zend_op  *opline,
                                      uint8_t         opcode,
                                      zend_ffi_type  *el_type,
                                      ir_ref          op1,
                                      zend_jit_addr   res_addr)
{
	ir_op op;
	ir_type type;
	ir_ref op2;
	ir_ref ref = IR_UNUSED;

	switch (opcode) {
		case ZEND_PRE_INC_OBJ:
		case ZEND_POST_INC_OBJ:
			op = IR_ADD;
			break;
		case ZEND_PRE_DEC_OBJ:
		case ZEND_POST_DEC_OBJ:
			op = IR_SUB;
			break;
		default:
			ZEND_UNREACHABLE();
			return 0;
	}

	zend_ffi_type_kind type_kind = el_type->kind;

	if (type_kind == ZEND_FFI_TYPE_ENUM) {
		type_kind = el_type->enumeration.kind;
	}
	switch (type_kind) {
		case ZEND_FFI_TYPE_FLOAT:
			type = IR_FLOAT;
			op2 = ir_CONST_FLOAT(1.0);
			break;
		case ZEND_FFI_TYPE_DOUBLE:
			type = IR_DOUBLE;
			op2 = ir_CONST_DOUBLE(1.0);
			break;
		case ZEND_FFI_TYPE_UINT8:
			type = IR_U8;
			op2 = ir_CONST_U8(1);
			break;
		case ZEND_FFI_TYPE_SINT8:
		case ZEND_FFI_TYPE_CHAR:
			type = IR_I8;
			op2 = ir_CONST_I8(1);
			break;
		case ZEND_FFI_TYPE_UINT16:
			type = IR_U16;
			op2 = ir_CONST_U16(1);
			break;
		case ZEND_FFI_TYPE_SINT16:
			type = IR_I16;
			op2 = ir_CONST_I16(1);
			break;
		case ZEND_FFI_TYPE_UINT32:
			type = IR_U32;
			op2 = ir_CONST_U32(1);
			break;
		case ZEND_FFI_TYPE_SINT32:
			type = IR_I32;
			op2 = ir_CONST_I32(1);
			break;
		case ZEND_FFI_TYPE_UINT64:
			type = IR_U64;
			op2 = ir_CONST_U64(1);
			break;
		case ZEND_FFI_TYPE_SINT64:
			type = IR_I64;
			op2 = ir_CONST_I64(1);
			break;
		case ZEND_FFI_TYPE_POINTER:
			ZEND_ASSERT(ZEND_FFI_TYPE(el_type->pointer.type)->size != 0);
			type = IR_ADDR;
			op2 = ir_CONST_LONG(ZEND_FFI_TYPE(el_type->pointer.type)->size);
			break;
		default:
			ZEND_UNREACHABLE();
			return 0;
	}

	ref = ir_LOAD(type, op1);

	if (res_addr && (opcode == ZEND_POST_INC_OBJ || opcode == ZEND_POST_DEC_OBJ)) {
		uint32_t res_type = IS_UNDEF;

		switch (type) {
			case IR_FLOAT:
				jit_set_Z_DVAL(jit, res_addr, ir_F2D(ref));
				res_type = IS_DOUBLE;
				break;
			case IR_DOUBLE:
				jit_set_Z_DVAL(jit, res_addr, ref);
				res_type = IS_DOUBLE;
				break;
			case IR_I8:
			case IR_I16:
#ifdef ZEND_ENABLE_ZVAL_LONG64
			case IR_I32:
				jit_set_Z_LVAL(jit, res_addr, ir_SEXT_L(ref));
				res_type = IS_LONG;
				break;
			case IR_I64:
#else
			case IR_I32:
#endif
				jit_set_Z_LVAL(jit, res_addr, ref);
				res_type = IS_LONG;
				break;
			case IR_U8:
			case IR_U16:
#ifdef ZEND_ENABLE_ZVAL_LONG64
			case IR_U32:
				jit_set_Z_LVAL(jit, res_addr, ir_ZEXT_L(ref));
				res_type = IS_LONG;
				break;
			case IR_U64:
#else
			case IR_U32:
#endif
				jit_set_Z_LVAL(jit, res_addr, ref);
				res_type = IS_LONG;
				break;
			case IR_ADDR:
				if ((el_type->attr & ZEND_FFI_ATTR_CONST)
				 && ZEND_FFI_TYPE(el_type->pointer.type)->kind == ZEND_FFI_TYPE_CHAR) {
					ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_string), jit_ZVAL_ADDR(jit, res_addr), ref);
				} else {
					ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_ffi_ptr),
						jit_ZVAL_ADDR(jit, res_addr), ir_CONST_ADDR(el_type), ref);
				}
				break;
			default:
				ZEND_UNREACHABLE();
				return 0;
		}
		if (res_type && Z_MODE(res_addr) != IS_REG) {
			jit_set_Z_TYPE_INFO(jit, res_addr, res_type);
		}
	}

	ref = ir_BINARY_OP(op, type, ref, op2);
	ir_STORE(op1, ref);

	if (res_addr && (opcode == ZEND_PRE_INC_OBJ || opcode == ZEND_PRE_DEC_OBJ)) {
		uint32_t res_type = IS_UNDEF;

		switch (type) {
			case IR_FLOAT:
				jit_set_Z_DVAL(jit, res_addr, ir_F2D(ref));
				res_type = IS_DOUBLE;
				break;
			case IR_DOUBLE:
				jit_set_Z_DVAL(jit, res_addr, ref);
				res_type = IS_DOUBLE;
				break;
			case IR_I8:
			case IR_I16:
#ifdef ZEND_ENABLE_ZVAL_LONG64
			case IR_I32:
				jit_set_Z_LVAL(jit, res_addr, ir_SEXT_L(ref));
				res_type = IS_LONG;
				break;
			case IR_I64:
#else
			case IR_I32:
#endif
				jit_set_Z_LVAL(jit, res_addr, ref);
				res_type = IS_LONG;
				break;
			case IR_U8:
			case IR_U16:
#ifdef ZEND_ENABLE_ZVAL_LONG64
			case IR_U32:
				jit_set_Z_LVAL(jit, res_addr, ir_ZEXT_L(ref));
				res_type = IS_LONG;
				break;
			case IR_U64:
#else
			case IR_U32:
#endif
				jit_set_Z_LVAL(jit, res_addr, ref);
				res_type = IS_LONG;
				break;
			case IR_ADDR:
				if ((el_type->attr & ZEND_FFI_ATTR_CONST)
				 && ZEND_FFI_TYPE(el_type->pointer.type)->kind == ZEND_FFI_TYPE_CHAR) {
					ir_CALL_2(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_string), jit_ZVAL_ADDR(jit, res_addr), ref);
				} else {
					ir_CALL_3(IR_VOID, ir_CONST_FC_FUNC(zend_jit_zval_ffi_ptr),
						jit_ZVAL_ADDR(jit, res_addr), ir_CONST_ADDR(el_type), ref);
				}
				break;
			default:
				ZEND_UNREACHABLE();
				return 0;
		}
		if (res_type && Z_MODE(res_addr) != IS_REG) {
			jit_set_Z_TYPE_INFO(jit, res_addr, res_type);
		}
	}

	return 1;
}

static int zend_jit_ffi_incdec_obj(zend_jit_ctx        *jit,
                                   const zend_op       *opline,
                                   const zend_op_array *op_array,
                                   zend_ssa            *ssa,
                                   const zend_ssa_op   *ssa_op,
                                   uint32_t             op1_info,
                                   zend_jit_addr        op1_addr,
                                   bool                 op1_indirect,
                                   zend_ffi_field      *field,
                                   zend_jit_addr        res_addr,
                                   zend_ffi_type       *op1_ffi_type,
                                   zend_jit_ffi_info   *ffi_info)
{
	zend_ffi_type *field_type = ZEND_FFI_TYPE(field->type);
	ir_ref obj_ref;

	obj_ref = zend_jit_ffi_guard(jit, opline, ssa, ssa_op->op1_use, ssa_op->op1_def, op1_info, op1_addr, op1_ffi_type, ffi_info);
	if (!obj_ref) {
		return 0;
	}

	ir_ref cdata_ref = zend_jit_ffi_unbox_ptr(jit, ffi_info, ssa_op->op1_use, ssa_op->op1_def, obj_ref);
	ir_ref ptr = ir_ADD_A(cdata_ref, ir_CONST_LONG(field->offset));

	if (!zend_jit_ffi_incdec_helper(jit, opline, opline->opcode, field_type, ptr, res_addr)) {
		return 0;
	}

	if (!op1_indirect) {
		jit_FREE_OP(jit, opline->op1_type, opline->op1, op1_info, opline);
	}

	return 1;
}

static int zend_jit_ffi_incdec_val(zend_jit_ctx        *jit,
                                   const zend_op       *opline,
                                   const zend_op_array *op_array,
                                   zend_ssa            *ssa,
                                   const zend_ssa_op   *ssa_op,
                                   uint32_t             op1_info,
                                   zend_jit_addr        op1_addr,
                                   bool                 op1_indirect,
                                   zend_jit_addr        res_addr,
                                   zend_ffi_type       *op1_ffi_type,
                                   zend_jit_ffi_info   *ffi_info)
{
	ir_ref obj_ref;

	obj_ref = zend_jit_ffi_guard(jit, opline, ssa, ssa_op->op1_use, ssa_op->op1_def, op1_info, op1_addr, op1_ffi_type, ffi_info);
	if (!obj_ref) {
		return 0;
	}

	ir_ref ptr = zend_jit_ffi_unbox_ptr(jit, ffi_info, ssa_op->op1_use, ssa_op->op1_def, obj_ref);

	if (!zend_jit_ffi_incdec_helper(jit, opline, opline->opcode, op1_ffi_type, ptr, res_addr)) {
		return 0;
	}

	if (!op1_indirect) {
		jit_FREE_OP(jit, opline->op1_type, opline->op1, op1_info, opline);
	}

	return 1;
}

static int zend_jit_ffi_incdec_sym(zend_jit_ctx        *jit,
                                   const zend_op       *opline,
                                   const zend_op_array *op_array,
                                   zend_ssa            *ssa,
                                   const zend_ssa_op   *ssa_op,
                                   uint32_t             op1_info,
                                   zend_jit_addr        op1_addr,
                                   bool                 op1_indirect,
                                   zend_ffi_symbol     *sym,
                                   zend_jit_addr        res_addr,
                                   HashTable           *op1_ffi_symbols,
                                   zend_jit_ffi_info   *ffi_info)
{
	zend_ffi_type *sym_type = ZEND_FFI_TYPE(sym->type);

	if (!zend_jit_ffi_symbols_guard(jit, opline, ssa, ssa_op->op1_use, ssa_op->op1_def, op1_info, op1_addr, op1_ffi_symbols, ffi_info)) {
		return 0;
	}

	ir_ref ptr = ir_CONST_ADDR(sym->addr);
	if (!zend_jit_ffi_incdec_helper(jit, opline, opline->opcode, sym_type, ptr, res_addr)) {
		return 0;
	}

	if (!op1_indirect) {
		jit_FREE_OP(jit, opline->op1_type, opline->op1, op1_info, opline);
	}

	return 1;
}

/*
 * Local variables:
 * tab-width: 4
 * c-basic-offset: 4
 * indent-tabs-mode: t
 * End:
 */
