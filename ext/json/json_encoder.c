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
  | Author: Omar Kilani <omar@php.net>                                   |
  |         Jakub Zelenka <bukka@php.net>                                |
  +----------------------------------------------------------------------+
*/

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "php.h"
#include "ext/standard/html.h"
#include "zend_smart_str.h"
#include "php_json.h"
#include "php_json_encoder.h"
#include "zend_portability.h"
#include <zend_exceptions.h>
#include "zend_enum.h"
#include "zend_property_hooks.h"
#include "zend_lazy_objects.h"
#include "zend_simd.h"
#include "zend_bitset.h"

static const char digits[] = "0123456789abcdef";

#ifdef XSSE2
static zend_always_inline __m128i php_json_escape_dirty_mask(
		__m128i chunk, bool esc_slash, bool esc_lt_gt, bool esc_amp, bool esc_apos)
{
	__m128i dirty = _mm_cmplt_epi8(chunk, _mm_set1_epi8(0x20));

	dirty = _mm_or_si128(dirty, _mm_cmpeq_epi8(chunk, _mm_set1_epi8('"')));
	dirty = _mm_or_si128(dirty, _mm_cmpeq_epi8(chunk, _mm_set1_epi8('\\')));
	if (esc_slash) {
		dirty = _mm_or_si128(dirty, _mm_cmpeq_epi8(chunk, _mm_set1_epi8('/')));
	}
	if (esc_lt_gt) {
		dirty = _mm_or_si128(dirty, _mm_cmpeq_epi8(chunk, _mm_set1_epi8('<')));
		dirty = _mm_or_si128(dirty, _mm_cmpeq_epi8(chunk, _mm_set1_epi8('>')));
	}
	if (esc_amp) {
		dirty = _mm_or_si128(dirty, _mm_cmpeq_epi8(chunk, _mm_set1_epi8('&')));
	}
	if (esc_apos) {
		dirty = _mm_or_si128(dirty, _mm_cmpeq_epi8(chunk, _mm_set1_epi8('\'')));
	}
	return dirty;
}

#if defined(__aarch64__) || defined(_M_ARM64)
#define PHP_JSON_DIRTY_BITMAP_LANE_BITS 4
#else
#define PHP_JSON_DIRTY_BITMAP_LANE_BITS 1
#endif

static zend_always_inline uint64_t php_json_escape_dirty_bitmap(
		__m128i chunk, bool esc_slash, bool esc_lt_gt, bool esc_amp, bool esc_apos)
{
	__m128i dirty = php_json_escape_dirty_mask(chunk, esc_slash, esc_lt_gt, esc_amp, esc_apos);
#if defined(__aarch64__) || defined(_M_ARM64)
	uint8x16_t dirty_u8 = vreinterpretq_u8_s8(dirty);
	return vget_lane_u64(
		vreinterpret_u64_u8(vshrn_n_u16(vreinterpretq_u16_u8(dirty_u8), 4)), 0);
#else
	return (uint64_t) (unsigned int) _mm_movemask_epi8(dirty);
#endif
}

static_assert(
	PHP_JSON_DIRTY_BITMAP_LANE_BITS == 1 || SIZEOF_ZEND_LONG == 8,
	"nibble-per-lane dirty bitmap requires a 64-bit zend_ulong for zend_ulong_ntz() to see all bits");

static zend_always_inline unsigned int php_json_dirty_bitmap_lane(uint64_t bitmap)
{
	return (unsigned int) (zend_ulong_ntz((zend_ulong) bitmap) / PHP_JSON_DIRTY_BITMAP_LANE_BITS);
}

static zend_always_inline uint64_t php_json_dirty_bitmap_advance(uint64_t bitmap, unsigned int lanes)
{
	return bitmap >> (lanes * PHP_JSON_DIRTY_BITMAP_LANE_BITS);
}
#endif

static zend_always_inline bool php_json_check_stack_limit(void)
{
#ifdef ZEND_CHECK_STACK_LIMIT
	return zend_call_stack_overflowed(EG(stack_limit));
#else
	return false;
#endif
}

/* {{{ Pretty printing support functions */

static inline void php_json_pretty_print_char(smart_str *buf, int options, char c) /* {{{ */
{
	if (options & PHP_JSON_PRETTY_PRINT) {
		smart_str_appendc(buf, c);
	}
}
/* }}} */

static inline void php_json_pretty_print_indent(smart_str *buf, int options, const php_json_encoder *encoder) /* {{{ */
{
	if (options & PHP_JSON_PRETTY_PRINT) {
		smart_str_alloc(buf, encoder->depth * 4, 0);
		for (int i = 0; i < encoder->depth; ++i) {
			smart_str_appendl(buf, "    ", 4);
		}
	}
}
/* }}} */

/* }}} */

static
#if defined(_MSC_VER) && defined(_M_ARM64)
// MSVC bug: https://developercommunity.visualstudio.com/t/corrupt-optimization-on-arm64-with-Ox-/10102551
zend_never_inline
#else
inline
#endif
bool php_json_is_valid_double(double d) /* {{{ */
{
	return !zend_isinf(d) && !zend_isnan(d);
}
/* }}} */

static inline void php_json_encode_double(smart_str *buf, double d, int options) /* {{{ */
{
	size_t len;
	char num[ZEND_DOUBLE_MAX_LENGTH];

	zend_gcvt(d, (int)PG(serialize_precision), '.', 'e', num);
	len = strlen(num);
	if (options & PHP_JSON_PRESERVE_ZERO_FRACTION && strchr(num, '.') == NULL && len < ZEND_DOUBLE_MAX_LENGTH - 2) {
		num[len++] = '.';
		num[len++] = '0';
		num[len] = '\0';
	}
	smart_str_appendl(buf, num, len);
}
/* }}} */

#define PHP_JSON_HASH_PROTECT_RECURSION(_tmp_ht) \
	do { \
		if (_tmp_ht) { \
			GC_TRY_PROTECT_RECURSION(_tmp_ht); \
		} \
	} while (0)

#define PHP_JSON_HASH_UNPROTECT_RECURSION(_tmp_ht) \
	do { \
		if (_tmp_ht) { \
			GC_TRY_UNPROTECT_RECURSION(_tmp_ht); \
		} \
	} while (0)

static zend_result php_json_encode_array(smart_str *buf, zval *val, int options, php_json_encoder *encoder) /* {{{ */
{
	bool encode_as_object = options & PHP_JSON_FORCE_OBJECT;
	HashTable *myht, *prop_ht;
	zend_refcounted *recursion_rc;

	if (php_json_check_stack_limit()) {
		encoder->error_code = PHP_JSON_ERROR_DEPTH;
		if (options & PHP_JSON_PARTIAL_OUTPUT_ON_ERROR) {
			smart_str_appendl(buf, "null", 4);
		}
		return FAILURE;
	}

	if (Z_TYPE_P(val) == IS_ARRAY) {
		myht = Z_ARRVAL_P(val);
		recursion_rc = (zend_refcounted *)myht;
		prop_ht = NULL;
		encode_as_object = encode_as_object || !zend_array_is_list(myht);
	} else if (Z_OBJ_P(val)->properties == NULL
	 && Z_OBJ_HT_P(val)->get_properties_for == NULL
	 && Z_OBJ_HT_P(val)->get_properties == zend_std_get_properties
	 && Z_OBJ_P(val)->ce->num_hooked_props == 0
	 && !zend_object_is_lazy(Z_OBJ_P(val))) {
		/* Optimized version without rebuilding properties HashTable */
		zend_object *obj = Z_OBJ_P(val);
		const zend_class_entry *ce = obj->ce;

		if (GC_IS_RECURSIVE(obj)) {
			encoder->error_code = PHP_JSON_ERROR_RECURSION;
			smart_str_appendl(buf, "null", 4);
			return FAILURE;
		}

		PHP_JSON_HASH_PROTECT_RECURSION(obj);

		smart_str_appendc(buf, '{');

		++encoder->depth;

		for (int i = 0; i < ce->default_properties_count; i++) {
			zend_property_info *prop_info = ce->properties_info_table[i];
			if (!prop_info) {
				continue;
			}
			if (ZSTR_VAL(prop_info->name)[0] == '\0' && ZSTR_LEN(prop_info->name) > 0) {
				/* Skip protected and private members. */
				continue;
			}
			zval *prop = OBJ_PROP(obj, prop_info->offset);
			if (Z_TYPE_P(prop) == IS_UNDEF) {
				continue;
			}

			php_json_pretty_print_char(buf, options, '\n');
			php_json_pretty_print_indent(buf, options, encoder);

			if (php_json_escape_string(buf, ZSTR_VAL(prop_info->name), ZSTR_LEN(prop_info->name),
					options & ~PHP_JSON_NUMERIC_CHECK, encoder) == FAILURE) {
				if (ZEND_HAS_OOM() || !(options & PHP_JSON_PARTIAL_OUTPUT_ON_ERROR)) {
					PHP_JSON_HASH_UNPROTECT_RECURSION(obj);
					return FAILURE;
				}
				if (buf->s) {
					ZEND_ASSERT(ZSTR_LEN(buf->s) >= 4);
					ZSTR_LEN(buf->s) -= 4;
					smart_str_appendl(buf, "\"\"", 2);
				}
			}

			smart_str_appendc(buf, ':');
			php_json_pretty_print_char(buf, options, ' ');

			if (php_json_encode_zval(buf, prop, options, encoder) == FAILURE &&
					!(options & PHP_JSON_PARTIAL_OUTPUT_ON_ERROR)) {
				PHP_JSON_HASH_UNPROTECT_RECURSION(obj);
				return FAILURE;
			}

			smart_str_appendc(buf, ',');
		}

		bool empty = ZSTR_VAL(buf->s)[ZSTR_LEN(buf->s) - 1] != ',';
		if (!empty) {
			/* Drop the trailing comma. */
			ZSTR_LEN(buf->s)--;
		}

		PHP_JSON_HASH_UNPROTECT_RECURSION(obj);
		if (encoder->depth > encoder->max_depth) {
			encoder->error_code = PHP_JSON_ERROR_DEPTH;
			if (!(options & PHP_JSON_PARTIAL_OUTPUT_ON_ERROR)) {
				return FAILURE;
			}
		}
		--encoder->depth;

		if (!empty) {
			php_json_pretty_print_char(buf, options, '\n');
			php_json_pretty_print_indent(buf, options, encoder);
		}
		smart_str_appendc(buf, '}');
		return SUCCESS;
	} else {
		zend_object *obj = Z_OBJ_P(val);
		prop_ht = myht = zend_get_properties_for(val, ZEND_PROP_PURPOSE_JSON);
		if (obj->ce->num_hooked_props == 0) {
			recursion_rc = (zend_refcounted *)prop_ht;
		} else {
			/* Protecting the object itself is fine here because myht is temporary and can't be
			 * referenced from a different place in the object graph. */
			recursion_rc = (zend_refcounted *)obj;
		}
		encode_as_object = true;
	}

	if (recursion_rc && GC_IS_RECURSIVE(recursion_rc)) {
		encoder->error_code = PHP_JSON_ERROR_RECURSION;
		smart_str_appendl(buf, "null", 4);
		zend_release_properties(prop_ht);
		return FAILURE;
	}

	PHP_JSON_HASH_PROTECT_RECURSION(recursion_rc);

	if (!encode_as_object) {
		smart_str_appendc(buf, '[');
	} else {
		smart_str_appendc(buf, '{');
	}

	++encoder->depth;

	uint32_t i = myht ? zend_hash_num_elements(myht) : 0;

	bool empty = true;
	if (i > 0) {
		zend_string *key;
		zval *data;
		zend_ulong index;

		ZEND_HASH_FOREACH_KEY_VAL_IND(myht, index, key, data) {
			bool need_dtor = false;
			zval tmp;
			ZVAL_UNDEF(&tmp);

			if (!encode_as_object) {
				ZEND_ASSERT(Z_TYPE_P(data) != IS_PTR);

				php_json_pretty_print_char(buf, options, '\n');
				php_json_pretty_print_indent(buf, options, encoder);
			} else {
				if (key) {
					if (ZSTR_VAL(key)[0] == '\0' && ZSTR_LEN(key) > 0 && Z_TYPE_P(val) == IS_OBJECT) {
						/* Skip protected and private members. */
						continue;
					}

					/* data is IS_PTR for properties with hooks. */
					if (UNEXPECTED(Z_TYPE_P(data) == IS_PTR)) {
						zend_property_info *prop_info = Z_PTR_P(data);
						if ((prop_info->flags & ZEND_ACC_VIRTUAL) && !prop_info->hooks[ZEND_PROPERTY_HOOK_GET]) {
							continue;
						}
						need_dtor = true;
						data = zend_read_property_ex(prop_info->ce, Z_OBJ_P(val), prop_info->name, /* silent */ true, &tmp);
						if (EG(exception)) {
							PHP_JSON_HASH_UNPROTECT_RECURSION(recursion_rc);
							zend_release_properties(prop_ht);
							zval_ptr_dtor(&tmp);
							return FAILURE;
						}
					}


					php_json_pretty_print_char(buf, options, '\n');
					php_json_pretty_print_indent(buf, options, encoder);

					if (php_json_escape_string(buf, ZSTR_VAL(key), ZSTR_LEN(key),
								options & ~PHP_JSON_NUMERIC_CHECK, encoder) == FAILURE) {
						if (ZEND_HAS_OOM() || !(options & PHP_JSON_PARTIAL_OUTPUT_ON_ERROR)) {
							PHP_JSON_HASH_UNPROTECT_RECURSION(recursion_rc);
							zend_release_properties(prop_ht);
							zval_ptr_dtor(&tmp);
							return FAILURE;
						}
						if (buf->s) {
							ZEND_ASSERT(ZSTR_LEN(buf->s) >= 4);
							ZSTR_LEN(buf->s) -= 4;
							smart_str_appendl(buf, "\"\"", 2);
						}
					}
				} else {
					php_json_pretty_print_char(buf, options, '\n');
					php_json_pretty_print_indent(buf, options, encoder);

					smart_str_appendc(buf, '"');
					smart_str_append_long(buf, (zend_long) index);
					smart_str_appendc(buf, '"');
				}

				smart_str_appendc(buf, ':');
				php_json_pretty_print_char(buf, options, ' ');
			}

			if (php_json_encode_zval(buf, data, options, encoder) == FAILURE &&
					!(options & PHP_JSON_PARTIAL_OUTPUT_ON_ERROR)) {
				PHP_JSON_HASH_UNPROTECT_RECURSION(recursion_rc);
				zend_release_properties(prop_ht);
				zval_ptr_dtor(&tmp);
				return FAILURE;
			}
			if (UNEXPECTED(need_dtor)) {
				zval_ptr_dtor(&tmp);
			}

			smart_str_appendc(buf, ',');
		} ZEND_HASH_FOREACH_END();

		empty = ZSTR_VAL(buf->s)[ZSTR_LEN(buf->s) - 1] != ',';
		if (!empty) {
			/* Drop the trailing comma. */
			ZSTR_LEN(buf->s)--;
		}
	}

	PHP_JSON_HASH_UNPROTECT_RECURSION(recursion_rc);

	if (encoder->depth > encoder->max_depth) {
		encoder->error_code = PHP_JSON_ERROR_DEPTH;
		if (!(options & PHP_JSON_PARTIAL_OUTPUT_ON_ERROR)) {
			zend_release_properties(prop_ht);
			return FAILURE;
		}
	}
	--encoder->depth;

	/* Only keep closing bracket on same line for empty arrays/objects */
	if (!empty) {
		php_json_pretty_print_char(buf, options, '\n');
		php_json_pretty_print_indent(buf, options, encoder);
	}

	if (!encode_as_object) {
		smart_str_appendc(buf, ']');
	} else {
		smart_str_appendc(buf, '}');
	}

	zend_release_properties(prop_ht);
	return SUCCESS;
}
/* }}} */

static zend_always_inline zend_result php_json_escape_dirty_char(
		smart_str *buf, const char **s_ptr, size_t *len_ptr, size_t *pos_ptr,
		int options, php_json_encoder *encoder, size_t checkpoint, size_t *consumed_ptr)
{
	const char *s = *s_ptr;
	size_t len = *len_ptr;
	size_t pos = *pos_ptr;
	char *dst;

	/* An escaped byte can append six. */
	if (ZEND_HAS_OOM()) {
		ZSTR_LEN(buf->s) = checkpoint;
		*s_ptr = s;
		*len_ptr = len;
		*pos_ptr = pos;
		*consumed_ptr = 0;
		return FAILURE;
	}

	if (pos) {
		smart_str_appendl(buf, s, pos);
		s += pos;
		pos = 0;
	}

	unsigned int us = (unsigned char)s[0];
	if (UNEXPECTED(us >= 0x80)) {
		zend_result status;
		us = php_next_utf8_char_fast((const unsigned char *)s, len, &pos, &status);

		/* check whether UTF8 character is correct */
		if (UNEXPECTED(status != SUCCESS)) {
			if (options & PHP_JSON_INVALID_UTF8_IGNORE) {
				/* ignore invalid UTF8 character */
			} else if (options & PHP_JSON_INVALID_UTF8_SUBSTITUTE) {
				/* Use Unicode character 'REPLACEMENT CHARACTER' (U+FFFD) */
				if (options & PHP_JSON_UNESCAPED_UNICODE) {
					smart_str_appendl(buf, "\xef\xbf\xbd", 3);
				} else {
					smart_str_appendl(buf, "\\ufffd", 6);
				}
			} else {
				ZSTR_LEN(buf->s) = checkpoint;
				encoder->error_code = PHP_JSON_ERROR_UTF8;
				if (options & PHP_JSON_PARTIAL_OUTPUT_ON_ERROR) {
					smart_str_appendl(buf, "null", 4);
				}
				*s_ptr = s;
				*len_ptr = len;
				*pos_ptr = pos;
				*consumed_ptr = pos;
				return FAILURE;
			}

		/* Escape U+2028/U+2029 line terminators, UNLESS both
		   JSON_UNESCAPED_UNICODE and
		   JSON_UNESCAPED_LINE_TERMINATORS were provided */
		} else if ((options & PHP_JSON_UNESCAPED_UNICODE)
		    && ((options & PHP_JSON_UNESCAPED_LINE_TERMINATORS)
				|| us < 0x2028 || us > 0x2029)) {
			smart_str_appendl(buf, s, pos);
		} else {
			/* From http://en.wikipedia.org/wiki/UTF16 */
			if (us >= 0x10000) {
				unsigned int next_us;

				us -= 0x10000;
				next_us = (unsigned short)((us & 0x3ff) | 0xdc00);
				us = (unsigned short)((us >> 10) | 0xd800);
				dst = smart_str_extend(buf, 6);
				dst[0] = '\\';
				dst[1] = 'u';
				dst[2] = digits[(us >> 12) & 0xf];
				dst[3] = digits[(us >> 8) & 0xf];
				dst[4] = digits[(us >> 4) & 0xf];
				dst[5] = digits[us & 0xf];
				us = next_us;
			}
			dst = smart_str_extend(buf, 6);
			dst[0] = '\\';
			dst[1] = 'u';
			dst[2] = digits[(us >> 12) & 0xf];
			dst[3] = digits[(us >> 8) & 0xf];
			dst[4] = digits[(us >> 4) & 0xf];
			dst[5] = digits[us & 0xf];
		}
		s += pos;
		len -= pos;
		*consumed_ptr = pos;
		pos = 0;
	} else {
		s++;
		switch (us) {
			case '"':
				if (options & PHP_JSON_HEX_QUOT) {
					smart_str_appendl(buf, "\\u0022", 6);
				} else {
					smart_str_appendl(buf, "\\\"", 2);
				}
				break;

			case '\\':
				smart_str_appendl(buf, "\\\\", 2);
				break;

			case '/':
				if (options & PHP_JSON_UNESCAPED_SLASHES) {
					smart_str_appendc(buf, '/');
				} else {
					smart_str_appendl(buf, "\\/", 2);
				}
				break;

			case '\b':
				smart_str_appendl(buf, "\\b", 2);
				break;

			case '\f':
				smart_str_appendl(buf, "\\f", 2);
				break;

			case '\n':
				smart_str_appendl(buf, "\\n", 2);
				break;

			case '\r':
				smart_str_appendl(buf, "\\r", 2);
				break;

			case '\t':
				smart_str_appendl(buf, "\\t", 2);
				break;

			case '<':
				if (options & PHP_JSON_HEX_TAG) {
					smart_str_appendl(buf, "\\u003C", 6);
				} else {
					smart_str_appendc(buf, '<');
				}
				break;

			case '>':
				if (options & PHP_JSON_HEX_TAG) {
					smart_str_appendl(buf, "\\u003E", 6);
				} else {
					smart_str_appendc(buf, '>');
				}
				break;

			case '&':
				if (options & PHP_JSON_HEX_AMP) {
					smart_str_appendl(buf, "\\u0026", 6);
				} else {
					smart_str_appendc(buf, '&');
				}
				break;

			case '\'':
				if (options & PHP_JSON_HEX_APOS) {
					smart_str_appendl(buf, "\\u0027", 6);
				} else {
					smart_str_appendc(buf, '\'');
				}
				break;

			default:
				ZEND_ASSERT(us < ' ');
				dst = smart_str_extend(buf, 6);
				dst[0] = '\\';
				dst[1] = 'u';
				dst[2] = '0';
				dst[3] = '0';
				dst[4] = digits[(us >> 4) & 0xf];
				dst[5] = digits[us & 0xf];
				break;
		}
		len--;
		*consumed_ptr = 1;
	}

	*s_ptr = s;
	*len_ptr = len;
	*pos_ptr = pos;
	return SUCCESS;
}

static zend_always_inline zend_result php_json_escape_scalar_tail(
		smart_str *buf, const char *s, size_t len, size_t pos,
		int options, php_json_encoder *encoder, size_t checkpoint)
{
	static const uint32_t charmap[8] = {
		0xffffffff, 0x500080c4, 0x10000000, 0x00000000,
		0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff};

	while (len) {
		unsigned int us = (unsigned char)s[pos];
		if (EXPECTED(!ZEND_BIT_TEST(charmap, us))) {
			pos++;
			len--;
		} else {
			size_t consumed;
			if (php_json_escape_dirty_char(buf, &s, &len, &pos, options, encoder, checkpoint, &consumed) == FAILURE) {
				return FAILURE;
			}
		}
	}

	smart_str_appendl(buf, s, pos);
	smart_str_appendc(buf, '"');
	return SUCCESS;
}

zend_result php_json_escape_string(
		smart_str *buf, const char *s, size_t len,
		int options, php_json_encoder *encoder) /* {{{ */
{
	size_t checkpoint;

	if (len == 0) {
		smart_str_appendl(buf, "\"\"", 2);
		return SUCCESS;
	}

	if (options & PHP_JSON_NUMERIC_CHECK) {
		double d;
		int type;
		zend_long p;

		if ((type = is_numeric_string(s, len, &p, &d, 0)) != 0) {
			if (type == IS_LONG) {
				smart_str_append_long(buf, p);
				return SUCCESS;
			} else if (type == IS_DOUBLE && php_json_is_valid_double(d)) {
				php_json_encode_double(buf, d, options);
				return SUCCESS;
			}
		}

	}
	checkpoint = buf->s ? ZSTR_LEN(buf->s) : 0;

	/* pre-allocate for string length plus 2 quotes */
	if (UNEXPECTED(smart_str_falloc(buf, len+2, 0, /* fallible */ true) == (size_t)-1)) {
		return FAILURE;
	}
	smart_str_appendc(buf, '"');

#ifdef XSSE2
	if (len >= sizeof(__m128i)) {
		size_t pos = 0;

		/* Loop-invariant for the whole call -- see
		 * php_json_escape_dirty_mask(). */
		bool esc_slash = !(options & PHP_JSON_UNESCAPED_SLASHES);
		bool esc_lt_gt = (options & PHP_JSON_HEX_TAG) != 0;
		bool esc_amp = (options & PHP_JSON_HEX_AMP) != 0;
		bool esc_apos = (options & PHP_JSON_HEX_APOS) != 0;

		/* Same narrowing as php_json_escape_dirty_mask(), as a bitmap
		 * instead of SIMD compares: a cheap pre-check against the
		 * CURRENT byte before paying for a load at all.  */
		uint32_t vec_charmap[8] = {
			0xffffffff, 0x500080c4, 0x10000000, 0x00000000,
			0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff};
		if (!esc_lt_gt) {
			vec_charmap[1] &= ~((1u << ('<' & 31)) | (1u << ('>' & 31)));
		}
		if (!esc_amp) {
			vec_charmap[1] &= ~(1u << ('&' & 31));
		}
		if (!esc_apos) {
			vec_charmap[1] &= ~(1u << ('\'' & 31));
		}
		if (!esc_slash) {
			vec_charmap[1] &= ~(1u << ('/' & 31));
		}

		while (len >= sizeof(__m128i)) {
			if (UNEXPECTED(ZEND_BIT_TEST(vec_charmap, (unsigned char) s[pos]))) {
				size_t consumed;
				if (php_json_escape_dirty_char(buf, &s, &len, &pos, options, encoder, checkpoint, &consumed) == FAILURE) {
					return FAILURE;
				}
				continue;
			}

			__m128i chunk = _mm_loadu_si128((const __m128i *)(s + pos));
			uint64_t bitmap = php_json_escape_dirty_bitmap(chunk, esc_slash, esc_lt_gt, esc_amp, esc_apos);

			if (bitmap == 0) {
				pos += sizeof(__m128i);
				len -= sizeof(__m128i);
				continue;
			}

			unsigned int chunk_left = sizeof(__m128i);
			for (;;) {
				unsigned int clean = php_json_dirty_bitmap_lane(bitmap);
				if (clean >= chunk_left) {
					pos += chunk_left;
					len -= chunk_left;
					break;
				}
				pos += clean;
				len -= clean;
				chunk_left -= clean;
				bitmap = php_json_dirty_bitmap_advance(bitmap, clean);

				size_t consumed;
				if (php_json_escape_dirty_char(buf, &s, &len, &pos, options, encoder, checkpoint, &consumed) == FAILURE) {
					return FAILURE;
				}
				if (consumed >= chunk_left) {
					break;
				}
				chunk_left -= (unsigned int) consumed;
				bitmap = php_json_dirty_bitmap_advance(bitmap, (unsigned int) consumed);
				if (bitmap == 0) {
					pos += chunk_left;
					len -= chunk_left;
					break;
				}
			}
		}

		return php_json_escape_scalar_tail(buf, s, len, pos, options, encoder, checkpoint);
	}
#endif

	return php_json_escape_scalar_tail(buf, s, len, 0, options, encoder, checkpoint);
}
/* }}} */

static zend_result php_json_encode_serializable_object(smart_str *buf, zend_object *obj, int options, php_json_encoder *encoder)
{
	zend_class_entry *ce = obj->ce;
	uint32_t *guard = zend_get_recursion_guard(obj);
	zval retval;
	zend_result return_code;

	ZEND_ASSERT(guard != NULL);

	if (ZEND_GUARD_IS_RECURSIVE(guard, JSON)) {
		encoder->error_code = PHP_JSON_ERROR_RECURSION;
		if (options & PHP_JSON_PARTIAL_OUTPUT_ON_ERROR) {
			smart_str_appendl(buf, "null", 4);
		}
		return FAILURE;
	}

	ZEND_GUARD_PROTECT_RECURSION(guard, JSON);

	/* jsonSerialize() may drop the last reference to the object, e.g. by
	 * nulling a reference that aliases the encoded array slot; keep it alive
	 * so the recursion guard and the identity check below stay valid. */
	GC_ADDREF(obj);

	zend_function *json_serialize_method = zend_hash_str_find_ptr(&ce->function_table, ZEND_STRL("jsonserialize"));
	ZEND_ASSERT(json_serialize_method != NULL && "This should be guaranteed prior to calling this function");
	zend_call_known_function(json_serialize_method, obj, ce, &retval, 0, NULL, NULL);
	/* An exception has occurred */
	if (Z_TYPE(retval) == IS_UNDEF) {
		if (options & PHP_JSON_PARTIAL_OUTPUT_ON_ERROR) {
			smart_str_appendl(buf, "null", 4);
		}
		ZEND_GUARD_UNPROTECT_RECURSION(guard, JSON);
		OBJ_RELEASE(obj);
		return FAILURE;
	}

	if (Z_TYPE(retval) == IS_OBJECT && Z_OBJ(retval) == obj) {
		/* Handle the case where jsonSerialize does: return $this; by going straight to encode array */
		ZEND_GUARD_UNPROTECT_RECURSION(guard, JSON);
		return_code = php_json_encode_array(buf, &retval, options, encoder);
	} else {
		/* All other types, encode as normal */
		return_code = php_json_encode_zval(buf, &retval, options, encoder);
		ZEND_GUARD_UNPROTECT_RECURSION(guard, JSON);
	}

	zval_ptr_dtor(&retval);
	OBJ_RELEASE(obj);

	return return_code;
}

static zend_result php_json_encode_serializable_enum(smart_str *buf, zval *val, int options, php_json_encoder *encoder)
{
	const zend_class_entry *ce = Z_OBJCE_P(val);
	if (ce->enum_backing_type == IS_UNDEF) {
		encoder->error_code = PHP_JSON_ERROR_NON_BACKED_ENUM;
		smart_str_appendc(buf, '0');
		return FAILURE;
	}

	zval *value_zv = zend_enum_fetch_case_value(Z_OBJ_P(val));
	return php_json_encode_zval(buf, value_zv, options, encoder);
}

zend_result php_json_encode_zval(smart_str *buf, zval *val, int options, php_json_encoder *encoder) /* {{{ */
{
	if (ZEND_HAS_OOM()) {
		return FAILURE;
	}
again:
	switch (Z_TYPE_P(val))
	{
		case IS_NULL:
			smart_str_appendl(buf, "null", 4);
			break;

		case IS_TRUE:
			smart_str_appendl(buf, "true", 4);
			break;
		case IS_FALSE:
			smart_str_appendl(buf, "false", 5);
			break;

		case IS_LONG:
			smart_str_append_long(buf, Z_LVAL_P(val));
			break;

		case IS_DOUBLE:
			if (php_json_is_valid_double(Z_DVAL_P(val))) {
				php_json_encode_double(buf, Z_DVAL_P(val), options);
			} else {
				encoder->error_code = PHP_JSON_ERROR_INF_OR_NAN;
				smart_str_appendc(buf, '0');
			}
			break;

		case IS_STRING:
			return php_json_escape_string(buf, Z_STRVAL_P(val), Z_STRLEN_P(val), options, encoder);

		case IS_OBJECT:
			if (instanceof_function(Z_OBJCE_P(val), php_json_serializable_ce)) {
				return php_json_encode_serializable_object(buf, Z_OBJ_P(val), options, encoder);
			}
			if (Z_OBJCE_P(val)->ce_flags & ZEND_ACC_ENUM) {
				return php_json_encode_serializable_enum(buf, val, options, encoder);
			}
			/* fallthrough -- Non-serializable object */
			ZEND_FALLTHROUGH;
		case IS_ARRAY: {
			/* Avoid modifications (and potential freeing) of the array through a reference when a
			 * jsonSerialize() method is invoked. */
			zval zv;
			zend_result res;
			ZVAL_COPY(&zv, val);
			res = php_json_encode_array(buf, &zv, options, encoder);
			zval_ptr_dtor_nogc(&zv);
			return res;
		}

		case IS_REFERENCE:
			val = Z_REFVAL_P(val);
			goto again;

		default:
			encoder->error_code = PHP_JSON_ERROR_UNSUPPORTED_TYPE;
			if (options & PHP_JSON_PARTIAL_OUTPUT_ON_ERROR) {
				smart_str_appendl(buf, "null", 4);
			}
			return FAILURE;
	}

	return SUCCESS;
}
/* }}} */
