/*
 * IR - Lightweight JIT Compilation Framework
 * (IR verification)
 * This file is part of the IR Project distributed under the MIT-style LICENSE.
 * Authors: Dmitry Stogov <dmitry@php.net>
 */

#include "ir.h"
#include "ir_private.h"

void ir_consistency_check(void)
{
	IR_ASSERT(IR_UNUSED == 0);
	IR_ASSERT(IR_NOP == 0);

	IR_ASSERT((int)IR_BOOL   == (int)IR_C_BOOL);
	IR_ASSERT((int)IR_U8     == (int)IR_C_U8);
	IR_ASSERT((int)IR_U16    == (int)IR_C_U16);
	IR_ASSERT((int)IR_U32    == (int)IR_C_U32);
	IR_ASSERT((int)IR_U64    == (int)IR_C_U64);
	IR_ASSERT((int)IR_ADDR   == (int)IR_C_ADDR);
	IR_ASSERT((int)IR_CHAR   == (int)IR_C_CHAR);
	IR_ASSERT((int)IR_I8     == (int)IR_C_I8);
	IR_ASSERT((int)IR_I16    == (int)IR_C_I16);
	IR_ASSERT((int)IR_I32    == (int)IR_C_I32);
	IR_ASSERT((int)IR_I64    == (int)IR_C_I64);
	IR_ASSERT((int)IR_DOUBLE == (int)IR_C_DOUBLE);
	IR_ASSERT((int)IR_FLOAT  == (int)IR_C_FLOAT);

	IR_ASSERT((IR_EQ ^ 1) == IR_NE);
	IR_ASSERT((IR_LT ^ 3) == IR_GT);
	IR_ASSERT((IR_GT ^ 3) == IR_LT);
	IR_ASSERT((IR_LE ^ 3) == IR_GE);
	IR_ASSERT((IR_GE ^ 3) == IR_LE);
	IR_ASSERT((IR_ULT ^ 3) == IR_UGT);
	IR_ASSERT((IR_UGT ^ 3) == IR_ULT);
	IR_ASSERT((IR_ULE ^ 3) == IR_UGE);
	IR_ASSERT((IR_UGE ^ 3) == IR_ULE);
	IR_ASSERT((IR_ORDERED ^ 1) == IR_UNORDERED);

	IR_ASSERT(IR_ADD + 1 == IR_SUB);
}

typedef struct {
	ir_arena  *arena;
	ir_bitset *use_set;
	ir_bitset *input_set;
} ir_check_ctx;

static bool ir_check_use_list(ir_check_ctx *check_ctx, const ir_ctx *ctx, ir_ref from, ir_ref to)
{
	ir_ref n, *p;
	ir_use_list *use_list = &ctx->use_lists[from];

	n = use_list->count;
	if (n > 16) {
		/* Avoid quadratic complexity by maintaining a temporary bit-set */
		ir_bitset set;

		if (!check_ctx->use_set || !(set = check_ctx->use_set[from])) {
			if (!check_ctx->arena) {
				check_ctx->arena = ir_arena_create(sizeof(ir_arena) +
					ctx->insns_count * sizeof(ir_bitset) +
					ir_bitset_len(ctx->insns_count) * sizeof(ir_bitset_base_t));
			}
			if (!check_ctx->use_set) {
				check_ctx->use_set = ir_arena_alloc(&check_ctx->arena, ctx->insns_count * sizeof(ir_bitset));
				memset(check_ctx->use_set, 0, ctx->insns_count * sizeof(ir_bitset));
			}
			check_ctx->use_set[from] = set = (ir_bitset)ir_arena_alloc(&check_ctx->arena,
				ir_bitset_len(ctx->insns_count) * sizeof(ir_bitset_base_t));
			memset(set, 0, ir_bitset_len(ctx->insns_count) * sizeof(ir_bitset_base_t));
			for (p = &ctx->use_edges[use_list->refs]; n > 0; p++, n--) {
				ir_bitset_incl(set, *p);
			}
		}
		return ir_bitset_in(set, to);
	}
	for (p = &ctx->use_edges[use_list->refs]; n > 0; p++, n--) {
		if (*p == to) {
			return 1;
		}
	}
	return 0;
}

static bool ir_check_input_list(ir_check_ctx *check_ctx, const ir_ctx *ctx, ir_ref from, ir_ref to)
{
	ir_insn *insn = &ctx->ir_base[to];
	ir_ref n, j, *p;

	n = ir_input_edges_count(ctx, insn);
	if (n > 16) {
		/* Avoid quadratic complexity by maintaining a temporary bit-set */
		ir_bitset set;

		if (!check_ctx->input_set || !(set = check_ctx->input_set[to])) {
			if (!check_ctx->arena) {
				check_ctx->arena = ir_arena_create(sizeof(ir_arena) +
					ctx->insns_count * sizeof(ir_bitset) +
					ir_bitset_len(ctx->insns_count) * sizeof(ir_bitset_base_t));
			}
			if (!check_ctx->input_set) {
				check_ctx->input_set = ir_arena_alloc(&check_ctx->arena, ctx->insns_count * sizeof(ir_bitset));
				memset(check_ctx->input_set, 0, ctx->insns_count * sizeof(ir_bitset));
			}
			check_ctx->input_set[to] = set = (ir_bitset)ir_arena_alloc(&check_ctx->arena,
				ir_bitset_len(ctx->insns_count) * sizeof(ir_bitset_base_t));
			memset(set, 0, ir_bitset_len(ctx->insns_count) * sizeof(ir_bitset_base_t));
			for (j = 1, p = insn->ops + 1; j <= n; j++, p++) {
				if (*p > 0) ir_bitset_incl(set, *p);
			}
		}
		return ir_bitset_in(set, from);
	}
	for (j = 1, p = insn->ops + 1; j <= n; j++, p++) {
		if (*p == from) {
			return 1;
		}
	}
	return 0;
}

static bool ir_check_domination(const ir_ctx *ctx, ir_ref def, ir_ref use)
{
	uint32_t b1 = ctx->cfg_map[def];
	uint32_t b2 = ctx->cfg_map[use];
	ir_block *blocks = ctx->cfg_blocks;
	uint32_t b1_depth = blocks[b1].dom_depth;
	const ir_block *bb2 = &blocks[b2];

	if (b1 == b2) {
		return def < use;
	}
	while (bb2->dom_depth > b1_depth) {
		b2 = bb2->dom_parent;
		bb2 = &blocks[b2];
	}
	return b1 == b2;
}

static bool ir_check_types_compatible(ir_type t1, ir_type t2)
{
	if (t1 == t2) {
		return 1;
	} else if (t1 == IR_ADDR) {
		return t2 == IR_UINTPTR_T || t2 == IR_INTPTR_T;
	} else if (t2 == IR_ADDR) {
		return t1 == IR_UINTPTR_T || t1 == IR_INTPTR_T;
	}
	return 0;
}

static bool ir_check_is_addr(ir_type type)
{
	return type == IR_ADDR;
//???	return ir_check_types_compatible(IR_ADDR, type);
}

/* returns the description of the expected input, or NULL if the input is valid */
static const char *ir_check_input_type(const ir_ctx *ctx, const ir_insn *insn, int j, ir_ref input)
{
	ir_type type = insn->type;
	ir_type input_type = ctx->ir_base[input].type;

	switch (insn->op) {
		case IR_SHL:
		case IR_SHR:
		case IR_SAR:
		case IR_ROL:
		case IR_ROR:
			if (j == 1) {
				if (input_type != type) return "the same type as result";
			} else if (j == 2 && IR_IS_CONST_REF(input) && IR_IS_SYM_CONST(ctx->ir_base[input].op)) {
				return "a non-symbolic integer";
			} else if (j == 2 && input_type != type) {
				/* shift amount may have any integer type */
				if (!IR_IS_TYPE_INT_NUM(input_type)) return "an integer";
			}
			return NULL;
		case IR_NOT:
			if (type == IR_BOOL) {
				if (!IR_IS_TYPE_INT(input_type)) return "an integer";
			} else {
				if (input_type != type) return "the same type as result";
			}
			return NULL;
		case IR_NEG:
		case IR_ABS:
			if (input_type != type) return "the same type as result";
			return NULL;
		case IR_COND:
			if (j == 1) {
				if (IR_IS_TYPE_VECTOR(type)) {
					if (!IR_IS_TYPE_VECTOR(input_type)
					 || !IR_IS_TYPE_INT(IR_VECTOR_BASE_TYPE(input_type))
					 || ir_type_size[IR_VECTOR_BASE_TYPE(type)] != ir_type_size[IR_VECTOR_BASE_TYPE(input_type)]
					 || IR_VECTOR_LENGTH(type) != IR_VECTOR_LENGTH(input_type)) {
						return "a vector of integers of the same width and length as result vector";
				    }
				} else if (!IR_IS_TYPE_INT(input_type)) {
					return "an integer";
				}
			} else {
				if (input_type != type) return "the same type as result";
			}
			return NULL;
		case IR_ADD:
		case IR_SUB:
		case IR_MUL:
		case IR_OR:
		case IR_AND:
		case IR_XOR:
			// TODO: As exception we should support only 3 cases:
			// ADDR = ADDR + [u]intptr_t
			// ADDR = ADDR - [u]intptr_t
			// [u]intptr_t = ADDR - ADDR
			// ???
			if (!ir_check_types_compatible(input_type, type)) return "the same type as result";
			return NULL;
		case IR_DIV:
		case IR_MOD:
			/* signedness comes from the result type, so mixing addr with intptr_t operands is ambiguous */
		case IR_ADD_OV:
		case IR_SUB_OV:
		case IR_MUL_OV:
		case IR_BSWAP:
		case IR_BITREVERSE:
		case IR_MIN:
		case IR_MAX:
		case IR_PHI:
		case IR_COPY:
		case IR_PI:
			if (input_type != type) return "the same type as result";
			return NULL;
		case IR_EQ:
		case IR_NE:
		case IR_LT:
		case IR_GE:
		case IR_LE:
		case IR_GT:
		case IR_ULT:
		case IR_UGE:
		case IR_ULE:
		case IR_UGT:
		case IR_ORDERED:
		case IR_UNORDERED:
			if (j == 1) {
				if (type == IR_BOOL) {
					if ((insn->op == IR_ORDERED || insn->op == IR_UNORDERED)
					 && !IR_IS_TYPE_FP(input_type)) {
						return "a floating-point number";
					} else if (!IR_IS_TYPE_SCALAR(input_type)) {
						return "a scalar";
					}
				} else if (IR_IS_TYPE_VECTOR(type)) {
					if (!IR_IS_TYPE_VECTOR(input_type)
					 || IR_VECTOR_LENGTH(type) != IR_VECTOR_LENGTH(input_type)
					 || IR_VECTOR_SIZE(type) != IR_VECTOR_SIZE(input_type)) {
						return "a vector of the same length as result";
					} else if ((insn->op == IR_ORDERED || insn->op == IR_UNORDERED)
					 && !IR_IS_TYPE_FP(IR_VECTOR_BASE_TYPE(input_type))) {
						return "a vector of floating-point numbers";
					}
				}
			} else if (j == 2) {
				if (input_type != ctx->ir_base[insn->op1].type) {
					return "the same type as ops[1]";
				}
			}
			return NULL;
		case IR_SEXT:
		case IR_ZEXT:
			if (IR_IS_TYPE_INT(type)) {
				if (!IR_IS_TYPE_INT(input_type)
				 || ir_type_size[input_type] >= ir_type_size[type]) {
					return "an integer smaller than result";
				}
			} else if (IR_IS_TYPE_VECTOR(type)) {
				if (!IR_IS_TYPE_VECTOR(input_type)
				 || IR_VECTOR_LENGTH(type) != IR_VECTOR_LENGTH(input_type)) {
					return "a vector of the same length as result";
				} else if (!IR_IS_TYPE_INT(IR_VECTOR_BASE_TYPE(input_type))
				 || ir_type_size[IR_VECTOR_BASE_TYPE(input_type)] >= ir_type_size[IR_VECTOR_BASE_TYPE(type)]) {
					return "a vector of integers smaller than in result vector";
				}
			}
			return NULL;
		case IR_TRUNC:
			if (IR_IS_TYPE_INT(type)) {
				if (!IR_IS_TYPE_INT(input_type)
				 || ir_type_size[input_type] <= ir_type_size[type]) {
					return "an integer larger than result";
				}
			} else if (IR_IS_TYPE_VECTOR(type)) {
				if (!IR_IS_TYPE_VECTOR(input_type)
				 || IR_VECTOR_LENGTH(type) != IR_VECTOR_LENGTH(input_type)) {
					return "a vector of the same length as result";
				} else if (!IR_IS_TYPE_INT(IR_VECTOR_BASE_TYPE(input_type))
				 || ir_type_size[IR_VECTOR_BASE_TYPE(input_type)] <= ir_type_size[IR_VECTOR_BASE_TYPE(type)]) {
					return "a vector of integers larger than in result vector";
				}
			}
			return NULL;
		case IR_INT2FP:
			if (IR_IS_TYPE_FP(type)) {
				if (!IR_IS_TYPE_INT(input_type)) return "an integer";
			} else if (IR_IS_TYPE_VECTOR(type)) {
				if (!IR_IS_TYPE_VECTOR(input_type)
				 || IR_VECTOR_LENGTH(type) != IR_VECTOR_LENGTH(input_type)) {
					return "a vector of the same length as result";
				} else if (!IR_IS_TYPE_INT(IR_VECTOR_BASE_TYPE(input_type))) {
					return "a vector of integers";
				}
			}
			return NULL;
		case IR_FP2FP:
			if (input_type == type) return "of a different type than result";
			IR_FALLTHROUGH;
		case IR_FP2INT:
			if (IR_IS_TYPE_SCALAR(type)) {
				if (!IR_IS_TYPE_FP(input_type)) return "a floating-point number";
			} else if (IR_IS_TYPE_VECTOR(type)) {
				if (!IR_IS_TYPE_VECTOR(input_type)
				 || IR_VECTOR_LENGTH(type) != IR_VECTOR_LENGTH(input_type)) {
					return "a vector of the same length as result";
				} else if (!IR_IS_TYPE_FP(IR_VECTOR_BASE_TYPE(input_type))) {
					return "a vector of floating-point numbers";
				}
			}
			return NULL;
		case IR_BITCAST:
			return ir_get_type_size(input_type) == ir_get_type_size(type) ? NULL : "of the same size as result";
		case IR_OVERFLOW:
			switch (ctx->ir_base[input].op) {
				case IR_ADD_OV:
				case IR_SUB_OV:
				case IR_MUL_OV:
					return NULL;
				default:
					return "ADD_OV, SUB_OV or MUL_OV";
			}
		case IR_EXTRACT:
			if (j == 1) {
				if (!IR_IS_TYPE_VECTOR(input_type)
				 || (IR_VECTOR_BASE_TYPE(input_type) != type
					/* element signedness may differ, as IR_FOLD(EXTRACT(LONG_CONST, _)) allows */
				  && (!IR_IS_TYPE_INT(IR_VECTOR_BASE_TYPE(input_type))
				   || !IR_IS_TYPE_INT(type)
				   || ir_type_size[IR_VECTOR_BASE_TYPE(input_type)] != ir_type_size[type]))) {
					return "a vector of result elements";
				}
			} else if (j == 2) {
				if (!IR_IS_TYPE_INT_NUM(input_type)) return "an integer";
			}
			return NULL;
		case IR_REPLACE:
			if (j == 1) {
				if (input_type != type) return "the same type as result";
			} else if (j == 2) {
				if (!IR_IS_TYPE_INT_NUM(input_type)) return "an integer";
			} else if (j == 3) {
				if (IR_IS_TYPE_VECTOR(type)
				 && IR_VECTOR_BASE_TYPE(type) != input_type
					/* element signedness may differ, as IR_FOLD(REPLACE(LONG_CONST, _)) allows */
				 && (!IR_IS_TYPE_INT(IR_VECTOR_BASE_TYPE(type))
				  || !IR_IS_TYPE_INT(input_type)
				  || ir_type_size[IR_VECTOR_BASE_TYPE(type)] != ir_type_size[input_type])) {
					return "a result element";
				}
			}
			return NULL;
		case IR_SPLAT:
			if (IR_IS_TYPE_VECTOR(type)
			 && IR_VECTOR_BASE_TYPE(type) != input_type
			 && (IR_VECTOR_BASE_TYPE(type) != IR_I8 || input_type != IR_CHAR)) {
				return "a result element";
			}
			return NULL;
		case IR_SHUFFLE:
			if (j == 1 || j == 2) {
				if (!IR_IS_TYPE_VECTOR(input_type)
				 || IR_VECTOR_BASE_TYPE(input_type) != IR_VECTOR_BASE_TYPE(type)) {
					return "a vector of the same type as result vector";
				} else if (j == 2 && input_type != ctx->ir_base[insn->op1].type) {
					return "the same type as ops[1]";
				}
			} else if (j == 3) {
				if (!IR_IS_TYPE_VECTOR(input_type)
				 || IR_VECTOR_LENGTH(type) != IR_VECTOR_LENGTH(input_type)) {
					return "a vector of the same length as result";
				} else if (!IR_IS_TYPE_INT(IR_VECTOR_BASE_TYPE(input_type))) {
					return "a vector of integers";
				}
			}
			return NULL;
		case IR_REDUCE:
			if (!IR_IS_TYPE_VECTOR(input_type)
			 || (IR_VECTOR_BASE_TYPE(input_type) != type
			  && (IR_VECTOR_BASE_TYPE(input_type) != IR_I8 || type != IR_CHAR))) {
				return "a vector compatible with result";
			}
			return NULL;
		case IR_PROTO:
		case IR_ARGVAL:
		case IR_BLOCK_END:
		case IR_VA_START:
		case IR_VA_END:
		case IR_VA_COPY:
		case IR_VA_ARG:
		case IR_IJMP:
		case IR_IGOTO:
			return ir_check_is_addr(input_type) ? NULL : "an address";
		case IR_EXITCALL:
			if (!ir_check_is_addr(input_type)
			 || !IR_IS_CONST_REF(input)
			 || (ctx->ir_base[input].op != IR_FUNC
			  && ctx->ir_base[input].op != IR_FUNC_ADDR
			  && ctx->ir_base[input].op != IR_ADDR)) {
				return "a constant function or address";
			}
			return NULL;
		case IR_GUARD:
		case IR_GUARD_NOT:
			if (j == 3) {
				return ir_check_is_addr(input_type) ? NULL : "an address";
			}
			IR_FALLTHROUGH;
		case IR_IF:
			return IR_IS_TYPE_INT(input_type) ? NULL : "an integer";
		case IR_CTPOP:
		case IR_CTLZ:
		case IR_CTTZ:
		case IR_ALLOCA:
		case IR_AFREE:
		case IR_SWITCH:
			return IR_IS_TYPE_INT(input_type) ? NULL : "an integer";
		case IR_CASE_VAL:
		case IR_CASE_RANGE:
			if (!IR_IS_CONST_REF(input) || !IR_IS_TYPE_INT(ctx->ir_base[input].op)) {
				return "an integer constant";
			}
			if (ctx->ir_base[insn->op1].op == IR_SWITCH
			 && input_type != ctx->ir_base[ctx->ir_base[insn->op1].op2].type) {
				return "the same type as SWITCH condition";
			}
			return NULL;
		case IR_VADDR:
			return ctx->ir_base[input].op == IR_VAR ? NULL : "VAR";
		default:
			return NULL;
	}
}

static bool ir_check_input(const ir_ctx *ctx, ir_ref i, const ir_insn *insn, int j, ir_ref input)
{
	const char *expected = ir_check_input_type(ctx, insn, j, input);

	if (expected) {
		fprintf(stderr, "ir_base[%d].ops[%d] (%d) must be %s (instruction %s, operand type ",
			i, j, input, expected, ir_op_name[insn->op]);
		ir_print_type_cname(ctx->ir_base[input].type, stderr);
		fprintf(stderr, ", result type ");
		ir_print_type_cname(insn->type, stderr);
		fprintf(stderr, ")\n");
		return 0;
	}
	return 1;
}

typedef struct _ir_check_case ir_check_case;

/* Detect duplicate case labels through Red-Black Tree */
struct _ir_check_case {
	uint64_t       min;
	uint64_t       max;
	ir_check_case *parent;
	ir_check_case *left;
	ir_check_case *right;
	uint8_t        color;
};

static void ir_check_case_rotate_left(ir_check_case **root, ir_check_case *p)
{
	ir_check_case *r = p->right;

	p->right = r->left;
	if (r->left) {
		r->left->parent = p;
	}
	r->parent = p->parent;
	if (!p->parent) {
		*root = r;
	} else if (p->parent->left == p) {
		p->parent->left = r;
	} else {
		p->parent->right = r;
	}
	r->left = p;
	p->parent = r;
}

static void ir_check_case_rotate_right(ir_check_case **root, ir_check_case *p)
{
	ir_check_case *l = p->left;

	p->left = l->right;
	if (l->right) {
		l->right->parent = p;
	}
	l->parent = p->parent;
	if (!p->parent) {
		*root = l;
	} else if (p->parent->right == p) {
		p->parent->right = l;
	} else {
		p->parent->left = l;
	}
	l->right = p;
	p->parent = l;
}

static void ir_check_case_balance(ir_check_case **root, ir_check_case *q)
{
	ir_check_case *p;

	while (q->parent && q->parent->color == 1) {
		if (q->parent == q->parent->parent->left) {
			p = q->parent->parent->right;
			if (p && p->color == 1) {
				q->parent->color = 0;
				p->color = 0;
				q->parent->parent->color = 1;
				q = q->parent->parent;
			} else {
				if (q == q->parent->right) {
					q = q->parent;
					ir_check_case_rotate_left(root, q);
				}
				q->parent->color = 0;
				q->parent->parent->color = 1;
				ir_check_case_rotate_right(root, q->parent->parent);
			}
		} else {
			p = q->parent->parent->left;
			if (p && p->color == 1) {
				q->parent->color = 0;
				p->color = 0;
				q->parent->parent->color = 1;
				q = q->parent->parent;
			} else {
				if (q == q->parent->left) {
					q = q->parent;
					ir_check_case_rotate_right(root, q);
				}
				q->parent->color = 0;
				q->parent->parent->color = 1;
				ir_check_case_rotate_left(root, q->parent->parent);
			}
		}
	}
	(*root)->color = 0;
}

/* Adds [min, max] to a red-black tree of disjoint ranges, extending an adjacent range or linking the free node q */
static bool ir_check_case_add(ir_arena **arena, ir_check_case **root, uint64_t min, uint64_t max)
{
	ir_check_case *q, *p = *root;

	if (p) {
		while (1) {
			if (min > p->min) {
				if (min <= p->max) return 0;
				if (p->right) {
					p = p->right;
				} else if (min == p->max + 1) {
					p->max = max;
					return 1;
				} else {
					q = ir_arena_alloc(arena, sizeof(ir_check_case));
					p->right = q;
					break;
				}
			} else if (min < p->min) {
				if (max >= p->min) return 0;
				if (p->left) {
					p = p->left;
				} else if (max + 1 == p->min) {
					p->min = min;
					return 1;
				} else {
					q = ir_arena_alloc(arena, sizeof(ir_check_case));
					p->left = q;
					break;
				}
			} else {
				return 0;
			}
		}
		q->min = min;
		q->max = max;
		q->parent = p;
		q->left = NULL;
		q->right = NULL;
		q->color = 1;
		ir_check_case_balance(root, q);
	} else {
		*root = p = ir_arena_alloc(arena, sizeof(ir_check_case));
		p->min = min;
		p->max = max;
		p->parent = NULL;
		p->left = NULL;
		p->right = NULL;
		p->color = 0;
	}
	return 1;
}

static bool ir_check_terminators(const ir_ctx *ctx)
{
	ir_ref ref, count = 0;

	for (ref = ctx->ir_base[1].op1; ref; ref = ctx->ir_base[ref].op3) {
		if (ref < 0 || ref >= ctx->insns_count) {
			fprintf(stderr, "ir_base[1].op1 terminator list reference (%d) is out of range\n", ref);
			return 0;
		}
		if (ctx->ir_base[ref].op >= IR_LAST_OP
		 || !(ir_op_flags[ctx->ir_base[ref].op] & IR_OP_FLAG_TERMINATOR)) {
			fprintf(stderr, "ir_base[1].op1 terminator list reference (%d) must be a terminator\n", ref);
			return 0;
		}
		if (++count >= ctx->insns_count) {
			fprintf(stderr, "ir_base[1].op1 terminator list is cyclic\n");
			return 0;
		}
	}
	return 1;
}

bool ir_check(const ir_ctx *ctx)
{
	ir_ref i, j, n, *p, use;
	ir_insn *insn, *use_insn;
	ir_type type;
	uint32_t flags;
	bool ok = 1;
	ir_check_ctx check_ctx;
	ir_ref last_bb_start = IR_UNUSED;
	ir_ref last_control = IR_UNUSED;
	ir_ref last_non_phi = IR_UNUSED;

	if (ctx->insns_count < 2 || ctx->ir_base[1].op != IR_START) {
		fprintf(stderr, "ir_base[1].op invalid opcode (%d)\n",
			(ctx->insns_count < 2) ? IR_NOP : ctx->ir_base[1].op);
		ok = 0;
	} else if (!ir_check_terminators(ctx)) {
		ok = 0;
	}

	check_ctx.arena = NULL;
	check_ctx.use_set = NULL;
	check_ctx.input_set = NULL;

	for (i = IR_UNUSED + 1, insn = ctx->ir_base + i; i < ctx->insns_count;) {
		if (insn->op >= IR_LAST_OP) {
			fprintf(stderr, "ir_base[%d].op invalid opcode (%d)\n", i, insn->op);
			ok = 0;
			break;
		}
		flags = ir_op_flags[insn->op];

		if (flags & IR_OP_FLAG_DATA) {
			IR_ASSERT((flags & (IR_OP_FLAG_MEM|IR_OP_FLAG_CONTROL)) == 0);
			if (insn->type == IR_VOID) {
				fprintf(stderr, "ir_base[%d].type must be set (instruction %s)\n", i, ir_op_name[insn->op]);
				ok = 0;
			} else {
				switch (insn->op) {
					case IR_EQ:
					case IR_NE:
					case IR_LT:
					case IR_GE:
					case IR_LE:
					case IR_GT:
					case IR_ULT:
					case IR_UGE:
					case IR_ULE:
					case IR_UGT:
					case IR_ORDERED:
					case IR_UNORDERED:
						if (insn->type != IR_BOOL && !IR_IS_TYPE_VECTOR(insn->type)) {
							fprintf(stderr, "ir_base[%d].type must be bool or vector (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_FP2INT:
						if (insn->type == IR_ADDR) {
							fprintf(stderr, "ir_base[%d].type must not be uintptr_t (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
							break;
						} else if (insn->type == IR_BOOL) {
							fprintf(stderr, "ir_base[%d].type must not be bool (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
							break;
						}
						IR_FALLTHROUGH;
					case IR_SEXT:
					case IR_ZEXT:
					case IR_TRUNC:
						if (!IR_IS_TYPE_INT(insn->type)
						 && (!IR_IS_TYPE_VECTOR(insn->type) || !IR_IS_TYPE_INT(IR_VECTOR_BASE_TYPE(insn->type)))) {
							fprintf(stderr, "ir_base[%d].type must be integer or vector (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_INT2FP:
					case IR_FP2FP:
						if (!IR_IS_TYPE_FP(insn->type)
						 && (!IR_IS_TYPE_VECTOR(insn->type) || !IR_IS_TYPE_FP(IR_VECTOR_BASE_TYPE(insn->type)))) {
							fprintf(stderr, "ir_base[%d].type must be real number or vector (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_PROTO:
					case IR_VADDR:
					case IR_FRAME_ADDR:
					case IR_ARGVAL:
						if (insn->type != IR_ADDR) {
							fprintf(stderr, "ir_base[%d].type must be uintptr_t (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_ADD:
					case IR_SUB:
					case IR_MUL:
					case IR_DIV:
					case IR_NEG:
					case IR_ABS:
						/* only logical operations keep a bool at 0 or 1 */
						if (insn->type == IR_BOOL) {
							fprintf(stderr, "ir_base[%d].type must not be bool (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_ADD_OV:
					case IR_SUB_OV:
					case IR_MUL_OV:
						if (!IR_IS_TYPE_INT(insn->type) || insn->type == IR_BOOL) {
							fprintf(stderr, "ir_base[%d].type must be integer (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_OVERFLOW:
						if (insn->type != IR_BOOL) {
							fprintf(stderr, "ir_base[%d].type must be bool (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_NOT:
						if (!IR_IS_TYPE_INT(insn->type)
						 && (!IR_IS_TYPE_VECTOR(insn->type) || !IR_IS_TYPE_INT(IR_VECTOR_BASE_TYPE(insn->type)))) {
							fprintf(stderr, "ir_base[%d].type must be bool, integer or vector (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_OR:
					case IR_AND:
					case IR_XOR:
						if (!IR_IS_TYPE_INT(insn->type)
						 && (!IR_IS_TYPE_VECTOR(insn->type) || !IR_IS_TYPE_INT(IR_VECTOR_BASE_TYPE(insn->type)))) {
							fprintf(stderr, "ir_base[%d].type must be integer or vector (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_MOD:
					case IR_SHL:
					case IR_SHR:
					case IR_SAR:
						if ((!IR_IS_TYPE_INT(insn->type) || insn->type == IR_BOOL)
						 && (!IR_IS_TYPE_VECTOR(insn->type) || !IR_IS_TYPE_INT(IR_VECTOR_BASE_TYPE(insn->type)))) {
							fprintf(stderr, "ir_base[%d].type must be integer or vector (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_ROL:
					case IR_ROR:
					case IR_BITREVERSE:
						if (!IR_IS_TYPE_INT(insn->type) || insn->type == IR_BOOL) {
							fprintf(stderr, "ir_base[%d].type must be integer (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_BSWAP:
						if (!IR_IS_TYPE_INT(insn->type)) {
							fprintf(stderr, "ir_base[%d].type must be integer (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						} else if (ir_type_size[insn->type] < 2) {
							fprintf(stderr, "ir_base[%d].type size must be at least 16 bits (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_CTPOP:
					case IR_CTLZ:
					case IR_CTTZ:
						if (!IR_IS_TYPE_INT(insn->type) || insn->type == IR_BOOL) {
							fprintf(stderr, "ir_base[%d].type must be integer (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						} else if (ir_type_size[insn->type] > sizeof(void*)) {
							fprintf(stderr, "ir_base[%d].type size must fit into a %d-bit integer (instruction %s)\n", i, (int)sizeof(void*) * 8, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_EXTRACT:
						if (!IR_IS_TYPE_INT(insn->type) && !IR_IS_TYPE_FP(insn->type)) {
							fprintf(stderr, "ir_base[%d].type must be integer or real (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					case IR_REPLACE:
					case IR_SPLAT:
					case IR_SHUFFLE:
						if (!IR_IS_TYPE_VECTOR(insn->type)) {
							fprintf(stderr, "ir_base[%d].type must be vector (instruction %s)\n", i, ir_op_name[insn->op]);
							ok = 0;
						}
						break;
					default:
						break;
				}
			}
		} else if (flags & IR_OP_FLAG_MEM) {
			IR_ASSERT(flags & IR_OP_FLAG_CONTROL);
			if ((flags & IR_OP_FLAG_MEM_MASK) == IR_OP_FLAG_MEM_LOAD) {
				if (insn->type == IR_VOID) {
					fprintf(stderr, "ir_base[%d].type must be set (instruction %s)\n", i, ir_op_name[insn->op]);
					ok = 0;
				}
			} else if ((flags & IR_OP_FLAG_MEM_MASK) == IR_OP_FLAG_MEM_ALLOC) {
				if (insn->type == IR_VOID) {
					fprintf(stderr, "ir_base[%d].type must be set (instruction %s)\n", i, ir_op_name[insn->op]);
					ok = 0;
				} else if (insn->type != IR_ADDR) {
					fprintf(stderr, "ir_base[%d].type must be uintptr_t (instruction %s)\n", i, ir_op_name[insn->op]);
					ok = 0;
				}
			} else if ((flags & IR_OP_FLAG_MEM_MASK) == IR_OP_FLAG_MEM_STORE) {
				if (insn->type != IR_VOID) {
					fprintf(stderr, "ir_base[%d].type must be empty (instruction %s)\n", i, ir_op_name[insn->op]);
					ok = 0;
				}
			} else {
				IR_ASSERT((flags & IR_OP_FLAG_MEM_MASK) == IR_OP_FLAG_MEM_CALL);
				if (insn->op == IR_EXITCALL) {
					if (insn->type == IR_VOID || !IR_IS_TYPE_INT(insn->type)) {
						fprintf(stderr, "ir_base[%d].type must be integer (instruction %s)\n", i, ir_op_name[insn->op]);
						ok = 0;
					} else if (ir_type_size[insn->type] > sizeof(void*)) {
						fprintf(stderr, "ir_base[%d].type size must fit into a %d-bit integer (instruction %s)\n", i, (int)sizeof(void*) * 8, ir_op_name[insn->op]);
						ok = 0;
					}
				}
			}
		} else if (flags & IR_OP_FLAG_CONTROL) {
			if (insn->type != IR_VOID) {
				fprintf(stderr, "ir_base[%d].type must be empty (instruction %s)\n", i, ir_op_name[insn->op]);
				ok = 0;
			}
		}

		/* check the linear instruction order */
		if ((ctx->flags2 & IR_LINEAR) || (ctx->flags & IR_NO_OPT)) {
			if (flags & IR_OP_FLAG_BB_START) {
				if (last_bb_start) {
					fprintf(stderr, "ir_base[%d] starts basic block before %d ends\n", i, last_bb_start);
					ok = 0;
				}
				last_bb_start = i;
				last_control = i;
				last_non_phi = IR_UNUSED;
			} else if (flags & IR_OP_FLAG_CONTROL) {
				last_non_phi = i;
				if (!last_bb_start) {
					fprintf(stderr, "ir_base[%d] instruction between basic blocks\n", i);
					ok = 0;
				} else if (insn->op1 != last_control) {
					if ((ctx->flags & IR_NO_OPT)
					 && ((insn->op == IR_ALLOCA && IR_IS_CONST_REF(insn->op2))
					  || (ctx->ir_base[insn->op1].op == IR_ALLOCA && IR_IS_CONST_REF(ctx->ir_base[insn->op1].op2))
					  || (ctx->ir_base[last_control].op == IR_ALLOCA && IR_IS_CONST_REF(ctx->ir_base[last_control].op2)))) {
						/* When compile with -O0, STATIC_ALLOCA may be anywere */
					} else {
						fprintf(stderr, "ir_base[%d].op1 incorrect control order (%d instead of %d)\n", i, insn->op1, last_control);
						ok = 0;
					}
				} else if ((ctx->flags2 & IR_LINEAR) && ctx->cfg_map[i] != ctx->cfg_map[last_bb_start]) {
					fprintf(stderr, "ir_base[%d] incorrect placement/mapping (%d instead of %d)\n", i, ctx->cfg_map[i], ctx->cfg_map[last_bb_start]);
					ok = 0;
				}
				if (flags & IR_OP_FLAG_BB_END) {
					last_bb_start = IR_UNUSED;
					last_control = IR_UNUSED;
				} else {
					last_control = i;
				}
			} else {
				if (!last_bb_start) {
					if ((ctx->flags & IR_NO_OPT) && insn->op == IR_NOP) {
						/* When compile with -O0, NOP may be anywere */
					} else {
						fprintf(stderr, "ir_base[%d] instruction between basic blocks\n", i);
						ok = 0;
					}
				} else if ((flags & IR_OP_FLAG_PINNED) && insn->op1 != last_bb_start) {
					if ((ctx->flags & IR_NO_OPT) && insn->op == IR_VAR) {
						/* When compile with -O0, VAR may be anywere */
					} else {
						fprintf(stderr, "ir_base[%d].op1 incorrect pinning (%d instead of %d)\n", i, insn->op1, last_bb_start);
						ok = 0;
					}
				} else if (insn->op == IR_PHI && last_non_phi) {
					fprintf(stderr, "ir_base[%d] PHIs must be placed right after block start\n", i);
					ok = 0;
				} else if ((ctx->flags2 & IR_LINEAR) && ctx->cfg_map[i] != ctx->cfg_map[last_bb_start]) {
					fprintf(stderr, "ir_base[%d] incorrect placement/mapping (%d instead of %d)\n", i, ctx->cfg_map[i], ctx->cfg_map[last_bb_start]);
					ok = 0;
				}
				/* VAR emits no code */
				if (insn->op != IR_PHI && insn->op != IR_VAR) {
					last_non_phi = i;
				}
			}
		}

		n = ir_input_edges_count(ctx, insn);
		for (j = 1, p = insn->ops + 1; j <= n; j++, p++) {
			use = *p;
			if (use != IR_UNUSED) {
				if (IR_IS_CONST_REF(use)) {
					if (IR_OPND_KIND(flags, j) != IR_OPND_DATA) {
						fprintf(stderr, "ir_base[%d].ops[%d] reference (%d) must not be constant\n", i, j, use);
						ok = 0;
					} else if (-use >= ctx->consts_count) {
						fprintf(stderr, "ir_base[%d].ops[%d] constant reference (%d) is out of range\n", i, j, use);
						ok = 0;
					} else if (!ir_check_input(ctx, i, insn, j, use)) {
						ok = 0;
					}
				} else {
					if (use >= ctx->insns_count) {
						fprintf(stderr, "ir_base[%d].ops[%d] insn reference (%d) is out of range\n", i, j, use);
						ok = 0;
						continue;
					}
					use_insn = &ctx->ir_base[use];
					if (use_insn->op == IR_VAR
					 && (j != 2
					  || (insn->op != IR_VLOAD
					   && insn->op != IR_VLOAD_v
					   && insn->op != IR_VSTORE
					   && insn->op != IR_VSTORE_v))
					 && (j != 1 || insn->op != IR_VADDR)) {
						fprintf(stderr, "ir_base[%d].ops[%d] (%d) %s must not use VAR\n", i, j, use, ir_op_name[insn->op]);
						ok = 0;
						continue;
					}
					switch (IR_OPND_KIND(flags, j)) {
						case IR_OPND_DATA:
							if (!(ir_op_flags[use_insn->op] & IR_OP_FLAG_DATA)) {
								if (!(ir_op_flags[use_insn->op] & IR_OP_FLAG_MEM)
								 || use_insn->type == IR_VOID) {
									fprintf(stderr, "ir_base[%d].ops[%d] reference (%d) must be DATA\n", i, j, use);
									ok = 0;
								}
							}
							if ((ctx->flags2 & IR_LINEAR)
							 && use >= i
							 && !(insn->op == IR_PHI && ctx->ir_base[insn->op1].op == IR_LOOP_BEGIN)) {
								fprintf(stderr, "ir_base[%d].ops[%d] invalid forward reference (%d)\n", i, j, use);
								ok = 0;
							}
							if (!ir_check_input(ctx, i, insn, j, use)) {
								ok = 0;
							}
							if ((ctx->flags2 & IR_LINEAR)
							 && ctx->cfg_map
							 && insn->op != IR_PHI
							 && !ir_check_domination(ctx, use, i)) {
								fprintf(stderr, "ir_base[%d].ops[%d] -> %d, %d doesn't dominate %d\n", i, j, use, use, i);
								ok = 0;
							}
							break;
						case IR_OPND_CONTROL:
							if (flags & IR_OP_FLAG_BB_START) {
								if (!(ir_op_flags[use_insn->op] & IR_OP_FLAG_BB_END)) {
									fprintf(stderr, "ir_base[%d].ops[%d] reference (%d) must be BB_END\n", i, j, use);
									ok = 0;
								} else if ((insn->op == IR_MERGE || insn->op == IR_LOOP_BEGIN)
										&& use_insn->op != IR_END
										&& use_insn->op != IR_LOOP_END) {
									fprintf(stderr, "ir_base[%d].ops[%d] reference ir_base[%d] (%s) must be END or LOOP_END\n", i, j, use, ir_op_name[use_insn->op]);
									ok = 0;
								} else if ((insn->op == IR_IF_TRUE || insn->op == IR_IF_FALSE)
										&& use_insn->op != IR_IF) {
									fprintf(stderr, "ir_base[%d].ops[%d] reference ir_base[%d] (%s) must be IF\n", i, j, use, ir_op_name[use_insn->op]);
									ok = 0;
								} else if ((insn->op == IR_CASE_VAL || insn->op == IR_CASE_RANGE || insn->op == IR_CASE_DEFAULT)
										&& use_insn->op != IR_SWITCH) {
									fprintf(stderr, "ir_base[%d].ops[%d] reference ir_base[%d] (%s) must be SWITCH\n", i, j, use, ir_op_name[use_insn->op]);
									ok = 0;
								}
							} else {
								if (ir_op_flags[use_insn->op] & IR_OP_FLAG_BB_END) {
									fprintf(stderr, "ir_base[%d].ops[%d] reference (%d) must not be BB_END\n", i, j, use);
									ok = 0;
								}
							}
							if ((ctx->flags2 & IR_LINEAR)
							 && use >= i
							 && !(insn->op == IR_LOOP_BEGIN)) {
								fprintf(stderr, "ir_base[%d].ops[%d] invalid forward reference (%d)\n", i, j, use);
								ok = 0;
							}
							break;
						case IR_OPND_CONTROL_DEP:
							if ((ctx->flags2 & IR_LINEAR)
							 && use >= i) {
								fprintf(stderr, "ir_base[%d].ops[%d] invalid forward reference (%d)\n", i, j, use);
								ok = 0;
							} else if (insn->op == IR_PHI) {
								ir_insn *merge_insn = &ctx->ir_base[insn->op1];
								if (merge_insn->op != IR_MERGE && merge_insn->op != IR_LOOP_BEGIN) {
									fprintf(stderr, "ir_base[%d].ops[%d] reference (%d) must be MERGE or LOOP_BEGIN\n", i, j, use);
									ok = 0;
								}
							}
							break;
						case IR_OPND_CONTROL_REF:
							if (!(ir_op_flags[use_insn->op] & IR_OP_FLAG_CONTROL)) {
								fprintf(stderr, "ir_base[%d].ops[%d] reference (%d) must be CONTROL\n", i, j, use);
								ok = 0;
							}
							break;
						case IR_OPND_CONTROL_GUARD:
							if (!(ir_op_flags[use_insn->op] & IR_OP_FLAG_BB_START)
							 && use_insn->op != IR_GUARD
							 && use_insn->op != IR_GUARD_NOT) {
								fprintf(stderr, "ir_base[%d].ops[%d] reference (%d) must be BB_START or GUARD\n", i, j, use);
								ok = 0;
							}
							break;
						default:
							fprintf(stderr, "ir_base[%d].ops[%d] reference (%d) of unsupported kind\n", i, j, use);
							ok = 0;
					}
				}
			} else if ((insn->op == IR_RETURN || insn->op == IR_UNREACHABLE) && j == 2) {
				/* pass (function returns void) */
			} else if (insn->op == IR_BEGIN && j == 1) {
				/* pass (start of unreachable basic block) */
			} else if (IR_OPND_KIND(flags, j) == IR_OPND_CONTROL_GUARD) {
				/* reference to control guard is optional */
			} else if (IR_OPND_KIND(flags, j) != IR_OPND_CONTROL_REF
					&& (insn->op != IR_SNAPSHOT || j == 1)) {
				fprintf(stderr, "ir_base[%d].ops[%d] missing reference (%d)\n", i, j, use);
				ok = 0;
			}
			if (ctx->use_lists
			 && use > 0
			 && !ir_check_use_list(&check_ctx, ctx, use, i)) {
				fprintf(stderr, "ir_base[%d].ops[%d] is not in use list (%d)\n", i, j, use);
				ok = 0;
			}
		}

		switch (insn->op) {
			case IR_START:
				if (i != 1) {
					fprintf(stderr, "ir_base[%d].op START must be the first instruction\n", i);
					ok = 0;
				}
				break;
			case IR_PHI:
				if (insn->inputs_count != ctx->ir_base[insn->op1].inputs_count + 1) {
					fprintf(stderr, "ir_base[%d] inconsistent PHI inputs_count (%d != %d)\n",
						i, insn->inputs_count, ctx->ir_base[insn->op1].inputs_count + 1);
					ok = 0;
				}
				break;
			case IR_LOAD:
			case IR_LOAD_v:
			case IR_STORE:
			case IR_STORE_v:
				if (n < 2 || insn->op2 <= -ctx->consts_count || insn->op2 >= ctx->insns_count) {
					/* invalid operand (already reported) */
					break;
				}
				type = ctx->ir_base[insn->op2].type;
				if (type != IR_ADDR
				 && (!IR_IS_TYPE_INT(type) || ir_type_size[type] != ir_type_size[IR_ADDR])) {
					fprintf(stderr, "ir_base[%d].op2 must have ADDR type (%s)\n",
						i, IR_IS_TYPE_VECTOR(type) ? "VECTOR" : ir_type_name[type]);
					ok = 0;
				}
				break;
			case IR_VLOAD:
			case IR_VLOAD_v:
			case IR_VSTORE:
			case IR_VSTORE_v:
				if (n < 2 || insn->op2 <= -ctx->consts_count || insn->op2 >= ctx->insns_count) {
					/* invalid operand (already reported) */
					break;
				}
				if (ctx->ir_base[insn->op2].op != IR_VAR) {
					fprintf(stderr, "ir_base[%d].op2 must be 'VAR' (%s)\n",
						i, ir_op_name[ctx->ir_base[insn->op2].op]);
					ok = 0;
				}
				break;
			case IR_RETURN:
				if (n < 2 || insn->op2 <= -ctx->consts_count || insn->op2 >= ctx->insns_count) {
					/* invalid operand (already reported) */
					break;
				}
				if (ctx->ret_type != (insn->op2 ? ctx->ir_base[insn->op2].type : IR_VOID)) {
					fprintf(stderr, "ir_base[%d].type incompatible return type\n", i);
					ok = 0;
				}
				break;
			case IR_TAILCALL:
				if (ctx->ret_type != insn->type) {
					fprintf(stderr, "ir_base[%d].type incompatible return type\n", i);
					ok = 0;
				}
				IR_FALLTHROUGH;
			case IR_CALL:
				if (n < 2) {
					fprintf(stderr, "ir_base[%d] %s must have a target\n", i, ir_op_name[insn->op]);
					ok = 0;
					break;
				}
				if (insn->op2 <= -ctx->consts_count || insn->op2 >= ctx->insns_count) {
					/* invalid operand (already reported) */
					break;
				}
				if (ctx->ir_base[insn->op2].type != IR_ADDR
				 || (IR_IS_CONST_REF(insn->op2)
				  && ctx->ir_base[insn->op2].op != IR_FUNC
				  && ctx->ir_base[insn->op2].op != IR_FUNC_ADDR
				  && ctx->ir_base[insn->op2].op != IR_ADDR)) {
					fprintf(stderr, "ir_base[%d].op2 (%d) target of %s must be a function or an address\n", i, insn->op2, ir_op_name[insn->op]);
					ok = 0;
				}
				break;
			case IR_PARAM:
				if (i > 2 && ctx->ir_base[i - 1].op != IR_PARAM) {
					fprintf(stderr, "ir_base[%d].op PARAMs must be used only right after START\n", i);
					ok = 0;
				} else if (insn->op3 != i - 1) {
					fprintf(stderr, "ir_base[%d].op3 PARAM number (%d) doesn't match its position\n", i, insn->op3);
					ok = 0;
				} else if (insn->op1 != 1) {
					fprintf(stderr, "ir_base[%d].op1 reference (%d) must be START\n", i, insn->op1);
					ok = 0;
				}
				break;
			case IR_OVERFLOW:
				if (insn->op1 <= -ctx->consts_count || insn->op1 >= ctx->insns_count) {
					break;
				}
				/* OVERFLOW reads the CPU flags set by its operand */
				if (((ctx->flags2 & IR_LINEAR) || (ctx->flags & IR_NO_OPT))
				 && insn->op1 != i - 1
				 && (ctx->ir_base[insn->op1].op == IR_ADD_OV
				  || ctx->ir_base[insn->op1].op == IR_SUB_OV
				  || ctx->ir_base[insn->op1].op == IR_MUL_OV)) {
					fprintf(stderr, "ir_base[%d] OVERFLOW must directly follow its operand (%d)\n", i, insn->op1);
					ok = 0;
				}
				break;
		}

		if (ctx->use_lists) {
			ir_use_list *use_list = &ctx->use_lists[i];
			ir_ref count, n = use_list->count;

			for (p = &ctx->use_edges[use_list->refs]; n > 0; p++, n--) {
				use = *p;
				if (!ir_check_input_list(&check_ctx, ctx, i, use)) {
					fprintf(stderr, "ir_base[%d] is in use list of ir_base[%d]\n", use, i);
					ok = 0;
				}
			}

			if ((flags & IR_OP_FLAG_CONTROL) && !(flags & IR_OP_FLAG_MEM)) {
				switch (insn->op) {
					case IR_SWITCH:
						/* may have many successors */
						if (use_list->count < 1) {
							fprintf(stderr, "ir_base[%d].op (SWITCH) must have at least 1 successor (%d)\n", i, use_list->count);
							ok = 0;
						} else {
							ir_type switch_type = ctx->ir_base[insn->op2].type;
							/* flipping the sign bit lets an unsigned comparison order signed values */
							uint64_t mask = IR_IS_TYPE_SIGNED(switch_type) ? 0x8000000000000000 : 0;
							ir_check_case *root = NULL;
							void *checkpoint;

							if (!check_ctx.arena) {
								check_ctx.arena = ir_arena_create(4096);
							}
							checkpoint = ir_arena_checkpoint(check_ctx.arena);
							count = 0;
							for (p = &ctx->use_edges[use_list->refs], n = use_list->count; n > 0; p++, n--) {
								ir_ref use = *p;
								ir_insn *case_insn = &ctx->ir_base[use];

								if (case_insn->op == IR_CASE_DEFAULT) {
									count++;
								} else if (case_insn->op == IR_CASE_VAL) {
									if (IR_IS_CONST_REF(case_insn->op2)
									 && -case_insn->op2 < ctx->consts_count
									 && ctx->ir_base[case_insn->op2].type == switch_type) {
										uint64_t val = ctx->ir_base[case_insn->op2].val.u64 ^ mask;

										if (!ir_check_case_add(&check_ctx.arena, &root, val, val)) {
											fprintf(stderr, "ir_base[%d] (CASE_VAL) duplicate case value\n", use);
											ok = 0;
										}
									}
								} else if (case_insn->op == IR_CASE_RANGE) {
									if (IR_IS_CONST_REF(case_insn->op2)
									 && -case_insn->op2 < ctx->consts_count
									 && ctx->ir_base[case_insn->op2].type == switch_type
									 && IR_IS_CONST_REF(case_insn->op3)
									 && -case_insn->op3 < ctx->consts_count
									 && ctx->ir_base[case_insn->op3].type == switch_type) {
										uint64_t min_val = ctx->ir_base[case_insn->op2].val.u64 ^ mask;
										uint64_t max_val = ctx->ir_base[case_insn->op3].val.u64 ^ mask;

										if (min_val > max_val) {
											ok = 0;
											fprintf(stderr, "ir_base[%d] (CASE_RANGE) bad range (min > max)\n", use);
										} else if (!ir_check_case_add(&check_ctx.arena, &root, min_val, max_val)) {
											fprintf(stderr, "ir_base[%d] (CASE_RANGE) duplicate case values\n", use);
											ok = 0;
										}
									}
								} else {
									fprintf(stderr, "ir_base[%d].op (SWITCH) successor ir_base[%d] (%s) must be CASE_VAL, CASE_RANGE or CASE_DEFAULT\n",
										i, *p, ir_op_name[case_insn->op]);
									ok = 0;
								}
							}
							if (count > 1) {
								fprintf(stderr, "ir_base[%d].op (SWITCH) must have at most 1 CASE_DEFAULT (%d)\n", i, count);
								ok = 0;
							}
							ir_arena_release(&check_ctx.arena, checkpoint);
						}
						break;
					case IR_IF:
						if (use_list->count != 2) {
							fprintf(stderr, "ir_base[%d].op (IF) must have 2 successors (%d)\n", i, use_list->count);
							ok = 0;
						} else {
							ir_op succ1 = ctx->ir_base[ctx->use_edges[use_list->refs]].op;
							ir_op succ2 = ctx->ir_base[ctx->use_edges[use_list->refs + 1]].op;

							if (!((succ1 == IR_IF_TRUE && succ2 == IR_IF_FALSE) || (succ1 == IR_IF_FALSE && succ2 == IR_IF_TRUE))) {
								fprintf(stderr, "ir_base[%d].op (IF) successors must be IF_TRUE and IF_FALSE (%s, %s)\n",
									i, ir_op_name[succ1], ir_op_name[succ2]);
								ok = 0;
							}
						}
						break;
					case IR_UNREACHABLE:
					case IR_RETURN:
						if (use_list->count == 1) {
							/* UNREACHABLE and RETURN may be linked with the following ENTRY by a fake edge */
							if (ctx->ir_base[ctx->use_edges[use_list->refs]].op == IR_ENTRY) {
								break;
							}
						}
						IR_FALLTHROUGH;
					case IR_IJMP:
						if (use_list->count != 0) {
							fprintf(stderr, "ir_base[%d].op (%s) must not have successors (%d)\n",
								i, ir_op_name[insn->op], use_list->count);
							ok = 0;
						}
						break;
					case IR_IGOTO:
					case IR_ASM_GOTO:
						break;
					default:
						/* skip data references */
						count = n = use_list->count;
						for (p = &ctx->use_edges[use_list->refs]; n > 0; p++, n--) {
							use = *p;
							if (!(ir_op_flags[ctx->ir_base[use].op] & IR_OP_FLAG_CONTROL)) {
								count--;
							}
						}
						if (count != 1) {
							if (insn->op == IR_CALL && count == 2) {
								/* result of CALL may be used as data in control instruction */
								break;
							}
							if ((insn->op == IR_LOOP_END || insn->op == IR_END) && count == 2) {
								/* LOOP_END/END may be linked with the following ENTRY by a fake edge */
								if (ctx->ir_base[ctx->use_edges[use_list->refs]].op == IR_ENTRY) {
									count--;
								}
								if (ctx->ir_base[ctx->use_edges[use_list->refs + 1]].op == IR_ENTRY) {
									count--;
								}
								if (count == 1) {
									break;
								}
							}
							if (count == 0
							 && (insn->op == IR_END || insn->op == IR_LOOP_END)
							 && (!ctx->cfg_map
							  || !ctx->cfg_map[i]
							  || (ctx->cfg_blocks[ctx->cfg_map[i]].flags & IR_BB_UNREACHABLE))) {
								/* Dead block */
								break;
							}
							fprintf(stderr, "ir_base[%d].op (%s) must have 1 successor (%d)\n",
								i, ir_op_name[insn->op], count);
							ok = 0;
						}
						break;
				}
			} else if (flags & IR_OP_FLAG_MEM) {
				ir_ref *first = &ctx->use_edges[use_list->refs];
				ir_ref *q;

				count = 0;
				n = use_list->count;
				for (p = first; n > 0; p++, n--) {
					use = *p;
					if ((ir_op_flags[ctx->ir_base[use].op] & IR_OP_FLAG_CONTROL)
					 && ctx->ir_base[use].op1 == i) {
						/* a successor that also uses the result as data is listed more than once */
						for (q = first; q < p && *q != use; q++);
						if (q == p) {
							count++;
						}
					}
				}
				if (count != 1) {
					fprintf(stderr, "ir_base[%d].op (%s) must have 1 successor (%d)\n",
						i, ir_op_name[insn->op], count);
					ok = 0;
				}
			}
		}
		n = ir_insn_inputs_to_len(n);
		i += n;
		insn += n;
	}

	if (check_ctx.arena) {
		ir_arena_free(check_ctx.arena);
	}

	if (!ok && (ctx->flags & IR_ABORT_ON_ERROR)) {
//		ir_dump_codegen(ctx, stderr);
		IR_ABORT("IR check failed");
	}

	return ok;
}

bool ir_check_prototype(const ir_ctx *ctx, uint32_t flags, uint8_t ret_type, uint32_t params_count, uint8_t *param_types)
{
	bool ok = 1;
	ir_ref ref = 2;
	uint32_t n = 0;

	while (ref < ctx->insns_count && ctx->ir_base[ref].op == IR_PARAM) {
		if (n >= params_count) {
			fprintf(stderr, "parameter count doesn't match function signature\n");
			ok = 0;
			break;
		} else if (ctx->ir_base[ref].type != param_types[n]) {
			fprintf(stderr, "parameter %d type doesn't match function signature\n", n);
			ok = 0;
		}
		ref++;
		n++;
	}

	if (n < params_count) {
		fprintf(stderr, "parameter count doesn't match function signature\n");
		ok = 0;
	}
	if ((flags & IR_VARARG_FUNC) != (ctx->flags & IR_VARARG_FUNC)) {
		fprintf(stderr, "IR_VARARG_FUNC flag doesn't match function signature\n");
		ok = 0;
	}
	if (ret_type != ctx->ret_type) {
		fprintf(stderr, "return type doesn't match function signature\n");
		ok = 0;
	}
	if ((flags & IR_CALL_CONV_MASK) != (ctx->flags & IR_CALL_CONV_MASK)) {
		fprintf(stderr, "calling convention doesn't match function signature\n");
		ok = 0;
	}

	return ok;
}
