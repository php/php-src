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
   | Author: Ed Batutis <ed@batutis.com>								  |
   +----------------------------------------------------------------------+
 */

/* {{{ includes */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#if __cplusplus >= 201703L
#include <string_view>
#include <unicode/unistr.h>
#endif

#include <php.h>
#include "ext/standard/php_string.h"
#include "grapheme.h"
#include "grapheme_util.h"

#include <unicode/utypes.h>
#include <unicode/utf8.h>
#include <unicode/ucol.h>
#include <unicode/ustring.h>
#include <unicode/ubrk.h>
#include <unicode/unorm2.h>

/* }}} */

/* {{{ Get number of graphemes in a string */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_strlen)
{
	char* string;
	size_t string_len;
	UChar* ustring = nullptr;
	int ustring_len = 0;
	zend_long ret_len;
	UErrorCode status;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STRING(string, string_len)
	ZEND_PARSE_PARAMETERS_END();

	ret_len = grapheme_ascii_check((unsigned char *)string, string_len);

	if ( ret_len >= 0 )
		RETURN_LONG(string_len);

	/* convert the string to UTF-16. */
	status = U_ZERO_ERROR;
	intl_convert_utf8_to_utf16(&ustring, &ustring_len, string, string_len, &status );

	if ( U_FAILURE( status ) ) {
		/* Set global error code. */
		intl_error_set_code( nullptr, status );

		/* Set error messages. */
		intl_error_set_custom_msg( nullptr, "Error converting input string to UTF-16");
		if (ustring) {
			efree( ustring );
		}
		RETURN_NULL();
	}

	ret_len = grapheme_split_string(ustring, ustring_len, nullptr, 0 );

	if (ustring) {
		efree( ustring );
	}

	if (ret_len >= 0) {
		RETVAL_LONG(ret_len);
	} else {
		RETVAL_FALSE;
	}
}
/* }}} */

/* {{{ Find position of first occurrence of a string within another */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_strpos)
{
	char *haystack, *needle, *locale = "";
	size_t haystack_len, needle_len, locale_len = 0;
	const char *found;
	zend_long loffset = 0;
	int32_t offset = 0;
	size_t noffset = 0;
	zend_long ret_pos;

	ZEND_PARSE_PARAMETERS_START(2, 4)
		Z_PARAM_STRING(haystack, haystack_len)
		Z_PARAM_STRING(needle, needle_len)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(loffset)
		Z_PARAM_PATH(locale, locale_len)
	ZEND_PARSE_PARAMETERS_END();

	if (UNEXPECTED(OUTSIDE_STRING(loffset, haystack_len))) {
		zend_argument_value_error(3, "must be contained in argument #1 ($haystack)");
		RETURN_THROWS();
	}

	/* we checked that it will fit: */
	offset = (int32_t) loffset;
	noffset = offset >= 0 ? offset : (int32_t)haystack_len + offset;

	/* the offset is 'grapheme count offset' so it still might be invalid - we'll check it later */

	/* The ASCII shortcuts compare bytes in place of the root collation used without a locale.
	 * A locale can tailor ASCII (Turkish i, Danish aa, collation strength), so with one
	 * we always go through the collator. */
	if (offset >= 0 && locale_len == 0 && grapheme_ascii_check((unsigned char *)haystack, haystack_len) >= 0) {
		/* quick check to see if the string might be there
		 * I realize that 'offset' is 'grapheme count offset' but will work in spite of that
		*/
		found = php_memnstr(haystack + noffset, needle, needle_len, haystack + haystack_len);

		/* if it isn't there the we are done */
		if (found) {
			RETURN_LONG(found - haystack);
		}
		if (grapheme_ascii_check((unsigned char *)needle, needle_len) >= 0) {
			RETURN_FALSE;
		}
	}

	/* do utf16 part of the strpos */
	ret_pos = grapheme_strpos_utf16(haystack, haystack_len, needle, needle_len, offset, nullptr, /* fIgnoreCase */ 0, /* last */ 0, locale);

	if ( ret_pos >= 0 ) {
		RETURN_LONG(ret_pos);
	} else {
		RETURN_FALSE;
	}
}
/* }}} */

/* {{{ Find position of first occurrence of a string within another, ignoring case differences */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_stripos)
{
	char *haystack, *needle, *locale = "";
	size_t haystack_len, needle_len, locale_len = 0;
	const char *found;
	zend_long loffset = 0;
	int32_t offset = 0;
	zend_long ret_pos;
	int is_ascii;

	ZEND_PARSE_PARAMETERS_START(2, 4)
		Z_PARAM_STRING(haystack, haystack_len)
		Z_PARAM_STRING(needle, needle_len)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(loffset)
		Z_PARAM_PATH(locale, locale_len)
	ZEND_PARSE_PARAMETERS_END();

	if (UNEXPECTED(OUTSIDE_STRING(loffset, haystack_len))) {
		zend_argument_value_error(3, "must be contained in argument #1 ($haystack)");
		RETURN_THROWS();
	}

	/* we checked that it will fit: */
	offset = (int32_t) loffset;

	/* the offset is 'grapheme count offset' so it still might be invalid - we'll check it later */

	is_ascii = locale_len == 0 && grapheme_ascii_check((unsigned char *)haystack, haystack_len) >= 0;

	if ( is_ascii ) {
		char *haystack_dup, *needle_dup;
		size_t noffset = offset >= 0 ? (size_t)offset : haystack_len - (size_t)-(zend_long)offset;
		needle_dup = estrndup(needle, needle_len);
		zend_str_tolower(needle_dup, needle_len);
		haystack_dup = estrndup(haystack, haystack_len);
		zend_str_tolower(haystack_dup, haystack_len);

		found = php_memnstr(haystack_dup + noffset, needle_dup, needle_len, haystack_dup + haystack_len);
		ret_pos = found ? found - haystack_dup : -1;

		efree(haystack_dup);
		efree(needle_dup);

		if (ret_pos >= 0) {
			RETURN_LONG(ret_pos);
		}

		/* if needle was ascii too, we are all done, otherwise we need to try using Unicode to see what we get */
		if ( grapheme_ascii_check((unsigned char *)needle, needle_len) >= 0 ) {
			RETURN_FALSE;
		}
	}

	/* do utf16 part of the strpos */
	ret_pos = grapheme_strpos_utf16(haystack, haystack_len, needle, needle_len, offset, nullptr, /* fIgnoreCase */ 1, /*last */ 0, locale);

	if ( ret_pos >= 0 ) {
		RETURN_LONG(ret_pos);
	} else {
		RETURN_FALSE;
	}

}
/* }}} */

/* {{{ Find position of last occurrence of a string within another */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_strrpos)
{
	char *haystack, *needle;
	char *locale = "";
	size_t haystack_len, needle_len, locale_len = 0;
	zend_long loffset = 0;
	int32_t offset = 0;
	zend_long ret_pos;
	int is_ascii;

	ZEND_PARSE_PARAMETERS_START(2, 4)
		Z_PARAM_STRING(haystack, haystack_len)
		Z_PARAM_STRING(needle, needle_len)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(loffset)
		Z_PARAM_PATH(locale, locale_len)
	ZEND_PARSE_PARAMETERS_END();

	if (UNEXPECTED(OUTSIDE_STRING(loffset, haystack_len))) {
		zend_argument_value_error(3, "must be contained in argument #1 ($haystack)");
		RETURN_THROWS();
	}

	/* we checked that it will fit: */
	offset = (int32_t) loffset;

	/* the offset is 'grapheme count offset' so it still might be invalid - we'll check it later */

	is_ascii = locale_len == 0 && grapheme_ascii_check((unsigned char *)haystack, haystack_len) >= 0;

	if ( is_ascii ) {

		ret_pos = grapheme_strrpos_ascii(haystack, haystack_len, needle, needle_len, offset);

		if ( ret_pos >= 0 ) {
			RETURN_LONG(ret_pos);
		}

		/* if the needle was ascii too, we are done */

		if (  grapheme_ascii_check((unsigned char *)needle, needle_len) >= 0 ) {
			RETURN_FALSE;
		}

		/* else we need to continue via utf16 */
	}

	ret_pos = grapheme_strpos_utf16(haystack, haystack_len, needle, needle_len, offset, nullptr, /* f_ignore_case */ 0, /* last */ 1, locale);

	if ( ret_pos >= 0 ) {
		RETURN_LONG(ret_pos);
	} else {
		RETURN_FALSE;
	}


}
/* }}} */

/* {{{ Find position of last occurrence of a string within another, ignoring case */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_strripos)
{
	char *haystack, *needle, *locale = "";
	size_t haystack_len, needle_len, locale_len = 0;
	zend_long loffset = 0;
	int32_t offset = 0;
	zend_long ret_pos;
	int is_ascii;

	ZEND_PARSE_PARAMETERS_START(2, 4)
		Z_PARAM_STRING(haystack, haystack_len)
		Z_PARAM_STRING(needle, needle_len)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(loffset)
		Z_PARAM_PATH(locale, locale_len)
	ZEND_PARSE_PARAMETERS_END();

	if (UNEXPECTED(OUTSIDE_STRING(loffset, haystack_len))) {
		zend_argument_value_error(3, "must be contained in argument #1 ($haystack)");
		RETURN_THROWS();
	}

	/* we checked that it will fit: */
	offset = (int32_t) loffset;

	/* the offset is 'grapheme count offset' so it still might be invalid - we'll check it later */

	is_ascii = locale_len == 0 && grapheme_ascii_check((unsigned char *)haystack, haystack_len) >= 0;

	if ( is_ascii ) {
		char *needle_dup, *haystack_dup;

		needle_dup = estrndup(needle, needle_len);
		zend_str_tolower(needle_dup, needle_len);
		haystack_dup = estrndup(haystack, haystack_len);
		zend_str_tolower(haystack_dup, haystack_len);

		ret_pos = grapheme_strrpos_ascii(haystack_dup, haystack_len, needle_dup, needle_len, offset);

		efree(haystack_dup);
		efree(needle_dup);

		if ( ret_pos >= 0 ) {
			RETURN_LONG(ret_pos);
		}

		/* if the needle was ascii too, we are done */

		if (  grapheme_ascii_check((unsigned char *)needle, needle_len) >= 0 ) {
			RETURN_FALSE;
		}

		/* else we need to continue via utf16 */
	}

	ret_pos = grapheme_strpos_utf16(haystack, haystack_len, needle, needle_len, offset, nullptr, /* f_ignore_case */ 1, /*last */ 1, locale);

	if ( ret_pos >= 0 ) {
		RETURN_LONG(ret_pos);
	} else {
		RETURN_FALSE;
	}


}
/* }}} */

/* {{{ Returns part of a string */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_substr)
{
	char *str, *locale = "";
	zend_string *u8_sub_str;
	UChar *ustr;
	size_t str_len, locale_len = 0;
	int32_t ustr_len;
	zend_long lstart = 0, length = 0;
	int32_t start = 0;
	int iter_val;
	UErrorCode status;
	UBreakIterator* bi = nullptr;
	int sub_str_start_pos, sub_str_end_pos;
	int32_t (*iter_func)(UBreakIterator *);
	bool no_length = true;

	ZEND_PARSE_PARAMETERS_START(2, 4)
		Z_PARAM_STRING(str, str_len)
		Z_PARAM_LONG(lstart)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG_OR_NULL(length, no_length)
		Z_PARAM_PATH(locale, locale_len)
	ZEND_PARSE_PARAMETERS_END();

	if (!ZEND_IN_RANGE_OF(lstart, int32_t)) {
		zend_argument_value_error(2, "is too large");
		RETURN_THROWS();
	}

	start = (int32_t) lstart;

	if (no_length) {
		length = str_len;
	}

	if (!ZEND_IN_RANGE_OF(length, int32_t)) {
		zend_argument_value_error(3, "is too large");
		RETURN_THROWS();
	}

	/* the offset is 'grapheme count offset' so it still might be invalid - we'll check it later */

	if ( grapheme_ascii_check((unsigned char *)str, str_len) >= 0 ) {
		int32_t asub_str_len;
		char *sub_str;
		grapheme_substr_ascii(str, str_len, start, (int32_t)length, &sub_str, &asub_str_len);

		if ( nullptr == sub_str ) {
			intl_error_set( nullptr, U_ILLEGAL_ARGUMENT_ERROR, "invalid parameters");
			RETURN_FALSE;
		}

		RETURN_STRINGL(sub_str, asub_str_len);
	}

	ustr = nullptr;
	ustr_len = 0;
	status = U_ZERO_ERROR;
	intl_convert_utf8_to_utf16(&ustr, &ustr_len, str, str_len, &status);

	if ( U_FAILURE( status ) ) {
		/* Set global error code. */
		intl_error_set_code( nullptr, status );

		/* Set error messages. */
		intl_error_set_custom_msg( nullptr, "Error converting input string to UTF-16");
		if (ustr) {
			efree( ustr );
		}
		RETURN_FALSE;
	}

	bi = grapheme_get_break_iterator(&status);

	if( U_FAILURE(status) ) {
		RETURN_FALSE;
	}

	ubrk_setText(bi, ustr, ustr_len,	&status);

	if ( start < 0 ) {
		iter_func = ubrk_previous;
		ubrk_last(bi);
		iter_val = 1;
	}
	else {
		iter_func = ubrk_next;
		iter_val = -1;
	}

	sub_str_start_pos = 0;

	while ( start ) {
		sub_str_start_pos = iter_func(bi);

		if ( UBRK_DONE == sub_str_start_pos ) {
			break;
		}

		start += iter_val;
	}

	if (0 != start) {
		if (start > 0) {
			if (ustr) {
				efree(ustr);
			}
			ubrk_close(bi);
			RETURN_EMPTY_STRING();
		}

		sub_str_start_pos = 0;
		ubrk_first(bi);
	}

	/* OK to convert here since if str_len were big, convert above would fail */
	if (length >= (int32_t)str_len) {

		/* no length supplied or length is too big, return the rest of the string */

		status = U_ZERO_ERROR;
		u8_sub_str = intl_convert_utf16_to_utf8(ustr + sub_str_start_pos, ustr_len - sub_str_start_pos, &status);

		if (ustr) {
			efree( ustr );
		}
		ubrk_close( bi );

		if ( !u8_sub_str ) {
			/* Set global error code. */
			intl_error_set_code( nullptr, status );

			/* Set error messages. */
			intl_error_set_custom_msg( nullptr, "Error converting output string to UTF-8");

			RETURN_FALSE;
		}

		/* return the allocated string, not a duplicate */
		RETVAL_NEW_STR(u8_sub_str);
		return;
	}

	if(length == 0) {
		/* empty length - we've validated start, we can return "" now */
		if (ustr) {
			efree(ustr);
		}
		ubrk_close(bi);
		RETURN_EMPTY_STRING();
	}

	/* find the end point of the string to return */

	if ( length < 0 ) {
		iter_func = ubrk_previous;
		ubrk_last(bi);
		iter_val = 1;
	}
	else {
		iter_func = ubrk_next;
		iter_val = -1;
	}

	sub_str_end_pos = 0;

	while ( length ) {
		sub_str_end_pos = iter_func(bi);

		if ( UBRK_DONE == sub_str_end_pos ) {
			break;
		}

		length += iter_val;
	}

	ubrk_close(bi);

	if ( UBRK_DONE == sub_str_end_pos) {
		if (length < 0) {
			efree(ustr);
			RETURN_EMPTY_STRING();
		} else {
			sub_str_end_pos = ustr_len;
		}
	}

	if (sub_str_start_pos > sub_str_end_pos) {
		efree(ustr);
		RETURN_EMPTY_STRING();
	}

	status = U_ZERO_ERROR;
	u8_sub_str = intl_convert_utf16_to_utf8(ustr + sub_str_start_pos, ( sub_str_end_pos - sub_str_start_pos ), &status);

	efree( ustr );

	if ( !u8_sub_str ) {
		/* Set global error code. */
		intl_error_set_code( nullptr, status );

		/* Set error messages. */
		intl_error_set_custom_msg( nullptr, "Error converting output string to UTF-8");

		RETURN_FALSE;
	}

	 /* return the allocated string, not a duplicate */
	RETVAL_NEW_STR(u8_sub_str);
}
/* }}} */

/* {{{	strstr_common_handler */
static void strstr_common_handler(INTERNAL_FUNCTION_PARAMETERS, int f_ignore_case)
{
	char *haystack, *needle, *locale = "";
	const char *found;
	size_t haystack_len, needle_len, locale_len = 0;
	int32_t ret_pos, uchar_pos;
	bool part = false;

	ZEND_PARSE_PARAMETERS_START(2, 4)
		Z_PARAM_STRING(haystack, haystack_len)
		Z_PARAM_STRING(needle, needle_len)
		Z_PARAM_OPTIONAL
		Z_PARAM_BOOL(part)
		Z_PARAM_PATH(locale, locale_len)
	ZEND_PARSE_PARAMETERS_END();

	if ( !f_ignore_case
			&& locale_len == 0
			&& grapheme_ascii_check((unsigned char *)haystack, haystack_len) >= 0
			&& grapheme_ascii_check((unsigned char *)needle, needle_len) >= 0 ) {

		/* ASCII optimization: quick check to see if the string might be there */
		found = php_memnstr(haystack, needle, needle_len, haystack + haystack_len);

		/* if it isn't there the we are done */
		if ( !found ) {
			RETURN_FALSE;
		}

		size_t found_offset = found - haystack;

		if (part) {
			RETURN_STRINGL(haystack, found_offset);
		} else {
			RETURN_STRINGL(found, haystack_len - found_offset);
		}

	}

	/* need to work in utf16 */
	ret_pos = grapheme_strpos_utf16(haystack, haystack_len, needle, needle_len, 0, &uchar_pos, f_ignore_case, /* last */ 0, locale);

	if ( ret_pos < 0 ) {
		RETURN_FALSE;
	}

	/* uchar_pos is the 'nth' Unicode character position of the needle */

	ret_pos = 0;
	U8_FWD_N(haystack, ret_pos, haystack_len, uchar_pos);

	if (part) {
		RETURN_STRINGL(haystack, ret_pos);
	} else {
		RETURN_STRINGL(haystack + ret_pos, haystack_len - ret_pos);
	}

}
/* }}} */

/* {{{ Finds first occurrence of a string within another */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_strstr)
{
	strstr_common_handler(INTERNAL_FUNCTION_PARAM_PASSTHRU, 0 /* f_ignore_case */);
}
/* }}} */

/* {{{ Finds first occurrence of a string within another */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_stristr)
{
	strstr_common_handler(INTERNAL_FUNCTION_PARAM_PASSTHRU, 1 /* f_ignore_case */);
}
/* }}} */

/* {{{ grapheme_extract_charcount_iter - grapheme iterator for grapheme_extract MAXCHARS */
static inline int32_t
grapheme_extract_charcount_iter(UBreakIterator *bi, int32_t csize, unsigned char *pstr, int32_t str_len)
{
	int pos = 0;
	int ret_pos = 0;
	int break_pos, prev_break_pos;
	int count = 0;

	while ( 1 ) {
		pos = ubrk_next(bi);

		if ( UBRK_DONE == pos ) {
			break;
		}

		for ( break_pos = ret_pos; break_pos < pos; ) {
			count++;
			prev_break_pos = break_pos;
			U8_FWD_1(pstr, break_pos, str_len);

			if ( prev_break_pos == break_pos ) {
				/* something wrong - malformed utf8? */
				csize = 0;
				break;
			}
		}

		/* if we are beyond our limit, then the loop is done */
		if ( count > csize ) {
			break;
		}

		ret_pos = break_pos;
	}

	return ret_pos;
}
/* }}} */

/* {{{ grapheme_extract_bytecount_iter - grapheme iterator for grapheme_extract MAXBYTES */
static inline int32_t
grapheme_extract_bytecount_iter(UBreakIterator *bi, int32_t bsize, unsigned char *pstr, int32_t str_len)
{
	int pos = 0;
	int ret_pos = 0;

	while ( 1 ) {
		pos = ubrk_next(bi);

		if ( UBRK_DONE == pos ) {
			break;
		}

		if ( pos > bsize ) {
			break;
		}

		ret_pos = pos;
	}

	return ret_pos;
}
/* }}} */

/* {{{ grapheme_extract_count_iter - grapheme iterator for grapheme_extract COUNT */
static inline int32_t
grapheme_extract_count_iter(UBreakIterator *bi, int32_t size, unsigned char *pstr, int32_t str_len)
{
	int next_pos = 0;
	int ret_pos = 0;

	while ( size ) {
		next_pos = ubrk_next(bi);

		if ( UBRK_DONE == next_pos ) {
			break;
		}
		ret_pos = next_pos;
		size--;
	}

	return ret_pos;
}
/* }}} */

/* {{{ grapheme extract iter function pointer array */
typedef int32_t (*grapheme_extract_iter)(UBreakIterator * /*bi*/, int32_t /*size*/, unsigned char * /*pstr*/, int32_t /*str_len*/);

static const grapheme_extract_iter grapheme_extract_iters[] = {
	&grapheme_extract_count_iter,
	&grapheme_extract_bytecount_iter,
	&grapheme_extract_charcount_iter,
};
/* }}} */

/* {{{ Function to extract a sequence of default grapheme clusters */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_extract)
{
	char *str, *pstr;
	UText ut = UTEXT_INITIALIZER;
	size_t str_len;
	zend_long size; /* maximum number of grapheme clusters, bytes, or characters (based on extract_type) to return */
	zend_long lstart = 0; /* starting position in str in bytes */
	int32_t start = 0;
	zend_long extract_type = GRAPHEME_EXTRACT_TYPE_COUNT;
	UErrorCode status;
	UBreakIterator* bi = nullptr;
	int ret_pos;
	zval *next = nullptr; /* return offset of next part of the string */

	ZEND_PARSE_PARAMETERS_START(2, 5)
		Z_PARAM_STRING(str, str_len)
		Z_PARAM_LONG(size)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(extract_type)
		Z_PARAM_LONG(lstart)
		Z_PARAM_ZVAL(next)
	ZEND_PARSE_PARAMETERS_END();

	if (lstart < 0) {
		lstart += str_len;
	}

	if ( nullptr != next ) {
		ZEND_ASSERT(Z_ISREF_P(next));
		ZEND_TRY_ASSIGN_REF_LONG(next, lstart);
		if (UNEXPECTED(EG(exception))) {
			RETURN_THROWS();
		}
	}

	if ( extract_type < GRAPHEME_EXTRACT_TYPE_MIN || extract_type > GRAPHEME_EXTRACT_TYPE_MAX ) {
		zend_argument_value_error(3, "must be one of GRAPHEME_EXTR_COUNT, GRAPHEME_EXTR_MAXBYTES, or GRAPHEME_EXTR_MAXCHARS");
		RETURN_THROWS();
	}

	if (UNEXPECTED(lstart > INT32_MAX || lstart < 0 || (size_t)lstart >= str_len)) {
		intl_error_set( nullptr, U_ILLEGAL_ARGUMENT_ERROR, "start not contained in string");
		RETURN_FALSE;
	}

	if (UNEXPECTED(size < 0)) {
		zend_argument_value_error(2, "must be greater than or equal to 0");
		RETURN_THROWS();
	}

	if (UNEXPECTED(size > INT32_MAX)) {
		zend_argument_value_error(2, "is too large");
		RETURN_THROWS();
	}

	if (size == 0) {
		RETURN_EMPTY_STRING();
	}

	/* we checked that it will fit: */
	start = (int32_t) lstart;

	pstr = str + start;

	/* just in case pstr points in the middle of a character, move forward to the start of the next char */
	if ( !U8_IS_SINGLE(*pstr) && !U8_IS_LEAD(*pstr) ) {
		char *str_end = str + str_len;

		while ( !U8_IS_SINGLE(*pstr) && !U8_IS_LEAD(*pstr) ) {
			pstr++;
			start++;
			if ( pstr >= str_end ) {
				intl_error_set( nullptr, U_ILLEGAL_ARGUMENT_ERROR,
					"grapheme_extract: invalid input string");

				RETURN_FALSE;
			}
		}
	}

	str_len -= (pstr - str);

	/* if the string is all ASCII up to size+1 - or str_len whichever is first - then we are done.
		(size + 1 because the size-th character might be the beginning of a grapheme cluster)
	 */

	if ( -1 != grapheme_ascii_check((unsigned char *)pstr, MIN(size + 1, str_len)) ) {
		size_t nsize = MIN(size, str_len);
		if ( nullptr != next ) {
			ZEND_TRY_ASSIGN_REF_LONG(next, start + nsize);
		}
		RETURN_STRINGL(pstr, nsize);
	}

	status = U_ZERO_ERROR;
	utext_openUTF8(&ut, pstr, str_len, &status);

	if ( U_FAILURE( status ) ) {
		/* Set global error code. */
		intl_error_set_code( nullptr, status );

		/* Set error messages. */
		intl_error_set_custom_msg( nullptr, "Error opening UTF-8 text");

		RETURN_FALSE;
	}

	bi = nullptr;
	status = U_ZERO_ERROR;
	bi = grapheme_get_break_iterator(&status);

	ubrk_setUText(bi, &ut, &status);
	/* if the caller put us in the middle of a grapheme, we can't detect it in all cases since we
		can't back up. So, we will not do anything. */

	/* now we need to find the end of the chunk the user wants us to return */
	/* it's ok to convert str_len to in32_t since if it were too big intl_convert_utf8_to_utf16 above would fail */
	ret_pos = (*grapheme_extract_iters[extract_type])(bi, size, (unsigned char *)pstr, (int32_t)str_len);

	utext_close(&ut);
	ubrk_close(bi);

	if ( nullptr != next ) {
		ZEND_TRY_ASSIGN_REF_LONG(next, start + ret_pos);
	}

	RETURN_STRINGL(((char *)pstr), ret_pos);
}

PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_str_split)
{
	char *pstr, *end;
	zend_string *str;
	zend_long split_len = 1;

	UErrorCode ustatus = U_ZERO_ERROR;
	int32_t pos, current, i, end_len = 0;
	UBreakIterator* bi;
	UText *ut = nullptr;

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_STR(str)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(split_len)
	ZEND_PARSE_PARAMETERS_END();

	if (UNEXPECTED(split_len <= 0 || split_len > UINT_MAX / 4)) {
		zend_argument_value_error(2, "must be greater than 0 and less than or equal to %d", UINT_MAX / 4);
		RETURN_THROWS();
	}

	if (ZSTR_LEN(str) == 0) {
		RETURN_EMPTY_ARRAY();
	}

	pstr = ZSTR_VAL(str);
	ut = utext_openUTF8(ut, pstr, ZSTR_LEN(str), &ustatus);

	if ( U_FAILURE( ustatus ) ) {
		/* Set global error code. */
		intl_error_set_code( nullptr, ustatus );

		/* Set error messages. */
		intl_error_set_custom_msg( nullptr, "Error opening UTF-8 text");

		RETURN_FALSE;
	}

	bi = nullptr;
	ustatus = U_ZERO_ERROR;
	bi = grapheme_get_break_iterator(&ustatus);

	if( U_FAILURE(ustatus) ) {
		RETURN_FALSE;
	}

	ubrk_setUText(bi, ut, &ustatus);

	pos = 0;
	array_init(return_value);

	for (end = pstr, i = 0, current = 0; pos != UBRK_DONE;) {
		end_len = pos - current;
		pos = ubrk_next(bi);

		if (i == split_len - 1) {
			if ( pos != UBRK_DONE ) {
				add_next_index_stringl(return_value, pstr, pos - current);
				if (ZEND_HAS_OOM()) {
					goto oom;
				}
				end = pstr + pos - current;
				i = 0;
				pstr += pos - current;
				current = pos;
			}
		} else {
			i += 1;
		}
	}

	if (i != 0 && end_len != 0) {
		add_next_index_stringl(return_value, end, end_len);
	}

	utext_close(ut);
	ubrk_close(bi);
	return;

oom:
	utext_close(ut);
	ubrk_close(bi);
	RETURN_OOM();
}

U_CFUNC PHP_FUNCTION(grapheme_levenshtein)
{
	zend_string *string1, *string2;
	zend_long cost_ins = 1;
	zend_long cost_rep = 1;
	zend_long cost_del = 1;
	char *locale = "";
	size_t locale_len = 0;

	ZEND_PARSE_PARAMETERS_START(2, 6)
		Z_PARAM_STR(string1)
		Z_PARAM_STR(string2)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(cost_ins)
		Z_PARAM_LONG(cost_rep)
		Z_PARAM_LONG(cost_del)
		Z_PARAM_PATH(locale, locale_len)
	ZEND_PARSE_PARAMETERS_END();

	if (UNEXPECTED(cost_ins <= 0 || cost_ins > UINT_MAX / 4)) {
		zend_argument_value_error(3, "must be greater than 0 and less than or equal to %d", UINT_MAX / 4);
		RETURN_THROWS();
	}

	if (UNEXPECTED(cost_rep <= 0 || cost_rep > UINT_MAX / 4)) {
		zend_argument_value_error(4, "must be greater than 0 and less than or equal to %d", UINT_MAX / 4);
		RETURN_THROWS();
	}

	if (UNEXPECTED(cost_del <= 0 || cost_del > UINT_MAX / 4)) {
		zend_argument_value_error(5, "must be greater than 0 and less than or equal to %d", UINT_MAX / 4);
		RETURN_THROWS();
	}

	zend_long c0, c1, c2;
	zend_long retval;
	size_t i2;
	char *pstr1, *pstr2;

	UChar *ustring1 = nullptr;
	UChar *ustring2 = nullptr;

	int32_t ustring1_len = 0;
	int32_t ustring2_len = 0;
	int32_t current1 = 0;
	int32_t current2 = 0;
	int32_t pos1 = 0;
	int32_t pos2 = 0;

	UCollator *collator = nullptr;

	UErrorCode ustatus = U_ZERO_ERROR;

	/* When all costs are equal, levenshtein fulfills the requirements of a metric, which means
	 * that the distance is symmetric. If string1 is shorter than string2 we can save memory (and CPU time)
	 * by having shorter rows (p1 & p2). */
	if (ZSTR_LEN(string1) < ZSTR_LEN(string2) && cost_ins == cost_rep && cost_rep == cost_del) {
		zend_string *tmp = string1;
		string1 = string2;
		string2 = tmp;
	}

	pstr1 = ZSTR_VAL(string1);
	pstr2 = ZSTR_VAL(string2);

	intl_convert_utf8_to_utf16(&ustring1, &ustring1_len, pstr1, ZSTR_LEN(string1), &ustatus);

	if (ZEND_HAS_OOM()) {
		goto out_ustring1;
	}
	if (U_FAILURE(ustatus)) {
		intl_error_set_code(NULL, ustatus);

		intl_error_set_custom_msg(NULL, "Error converting input string to UTF-16");
		RETVAL_FALSE;
		goto out_ustring1;
	}

	intl_convert_utf8_to_utf16(&ustring2, &ustring2_len, pstr2, ZSTR_LEN(string2), &ustatus);

	if (ZEND_HAS_OOM()) {
		goto out_ustring2;
	}
	if (U_FAILURE(ustatus)) {
		intl_error_set_code(NULL, ustatus);

		intl_error_set_custom_msg(NULL, "Error converting input string to UTF-16");
		RETVAL_FALSE;
		goto out_ustring2;
	}

	UBreakIterator *bi1, *bi2;

	int32_t strlen_1, strlen_2;
	strlen_1 = grapheme_split_string(ustring1, ustring1_len, nullptr, 0);
	strlen_2 = grapheme_split_string(ustring2, ustring2_len, nullptr, 0);
	if (UNEXPECTED(strlen_1 < 0 || strlen_2 < 0)) {
		RETVAL_FALSE;
		goto out_ustring2;
	}

	if (strlen_1 == 0) {
		RETVAL_LONG(strlen_2 * cost_ins);
		goto out_ustring2;
	}
	if (strlen_2 == 0) {
		RETVAL_LONG(strlen_1 * cost_del);
		goto out_ustring2;
	}

	bi1 = grapheme_get_break_iterator(&ustatus);
	if (U_FAILURE(ustatus)) {
		intl_error_set_code(NULL, ustatus);
		intl_error_set_custom_msg(NULL, "Error on grapheme_get_break_iterator for argument #1 ($string1)");
		RETVAL_FALSE;
		goto out_bi1;
	}

	bi2 = grapheme_get_break_iterator(&ustatus);
	if (U_FAILURE(ustatus)) {
		intl_error_set_code(NULL, ustatus);
		intl_error_set_custom_msg(NULL, "Error on grapheme_get_break_iterator for argument #2 ($string2)");
		RETVAL_FALSE;
		goto out_bi2;
	}

	ubrk_setText(bi1, ustring1, ustring1_len, &ustatus);
	if (U_FAILURE(ustatus)) {
		intl_error_set_code(NULL, ustatus);

		intl_error_set_custom_msg(NULL, "Error on ubrk_setText for argument #1 ($string1)");
		RETVAL_FALSE;
		goto out_bi2;
	}

	ubrk_setText(bi2, ustring2, ustring2_len, &ustatus);
	if (U_FAILURE(ustatus)) {
		intl_error_set_code(NULL, ustatus);

		intl_error_set_custom_msg(NULL, "Error on ubrk_setText for argument #2 ($string2)");
		RETVAL_FALSE;
		goto out_bi2;
	}
	collator = ucol_open(locale, &ustatus);
	if (U_FAILURE(ustatus)) {
		intl_error_set_code(NULL, ustatus);

		intl_error_set_custom_msg(NULL, "Error on ucol_open");
		RETVAL_FALSE;
		goto out_collator;
	}

	zend_long *p1, *p2, *tmp;
	p1 = reinterpret_cast<zend_long *>(safe_femalloc((size_t) strlen_2 + 1, sizeof(zend_long), 0, /* fallible */ true));
	if (!p1) {
		goto out_collator;
	}
	p2 = reinterpret_cast<zend_long *>(safe_femalloc((size_t) strlen_2 + 1, sizeof(zend_long), 0, /* fallible */ true));
	if (!p2) {
		efree(p1);
		goto out_collator;
	}

	for (i2 = 0; i2 <= strlen_2; i2++) {
		p1[i2] = i2 * cost_ins;
	}

	while (true) {
		current1 = ubrk_current(bi1);
		pos1 = ubrk_next(bi1);
		if (pos1 == UBRK_DONE) {
			break;
		}
		p2[0] = p1[0] + cost_del;
		for (i2 = 0, pos2 = 0; pos2 != UBRK_DONE; i2++) {
			current2 = ubrk_current(bi2);
			pos2 = ubrk_next(bi2);
			if (pos2 == UBRK_DONE) {
				break;
			}
			if (ucol_strcoll(collator, ustring1 + current1, pos1 - current1, ustring2 + current2, pos2 - current2) == UCOL_EQUAL) {
				c0 = p1[i2];
			} else {
				c0 = p1[i2] + cost_rep;
			}
			c1 = p1[i2 + 1] + cost_del;
			if (c1 < c0) {
				c0 = c1;
			}
			c2 = p2[i2] + cost_ins;
			if (c2 < c0) {
				c0 = c2;
			}
			p2[i2 + 1] = c0;
		}
		ubrk_first(bi2);
		tmp = p1;
		p1 = p2;
		p2 = tmp;
	}

	retval = p1[strlen_2];
	RETVAL_LONG(retval);

	efree(p2);
	efree(p1);

out_collator:
	ucol_close(collator);
out_bi2:
	ubrk_close(bi2);
out_bi1:
	ubrk_close(bi1);
out_ustring2:
	efree(ustring2);
out_ustring1:
	efree(ustring1);
}

/* {{{ Returns the byte length, in the UTF-8 string str, of the first upos UTF-16 code units of ustr,
 * its UTF-16 conversion. */
static size_t grapheme_str_pad_utf8_offset(const zend_string *str, const UChar *ustr, int32_t upos)
{
	int32_t code_points = u_countChar32(ustr, upos);
	int32_t offset = 0;
	U8_FWD_N(ZSTR_VAL(str), offset, (int32_t) ZSTR_LEN(str), code_points);
	return offset;
}
/* }}} */

/* {{{ Counts the grapheme clusters of a UTF-8 string, but stops once limit clusters have been counted.
 * Also stores the number of bytes taken by its first prefix1 and prefix2 clusters in bytes1 and bytes2,
 * if the string has that many (0 otherwise). Returns false on failure. */
static bool grapheme_str_pad_measure(const zend_string *str, size_t limit, size_t *count,
	size_t prefix1, size_t *bytes1, size_t prefix2, size_t *bytes2)
{
	if (grapheme_ascii_check((const unsigned char *) ZSTR_VAL(str), ZSTR_LEN(str)) >= 0) {
		*count = ZSTR_LEN(str);
		*bytes1 = prefix1 <= ZSTR_LEN(str) ? prefix1 : 0;
		*bytes2 = prefix2 <= ZSTR_LEN(str) ? prefix2 : 0;
		return true;
	}

	if (UNEXPECTED(ZSTR_LEN(str) > INT32_MAX)) {
		intl_error_set_code(nullptr, U_INDEX_OUTOFBOUNDS_ERROR);
		intl_error_set_custom_msg(nullptr, "String is too long");
		return false;
	}

	/* Like grapheme_strlen(), work on UTF-16. The conversion also rejects invalid UTF-8. */
	UErrorCode ustatus = U_ZERO_ERROR;
	UChar *ustr = nullptr;
	int32_t ulen = 0;
	intl_convert_utf8_to_utf16(&ustr, &ulen, ZSTR_VAL(str), ZSTR_LEN(str), &ustatus);

	if (U_FAILURE(ustatus)) {
		intl_error_set_code(nullptr, ustatus);
		intl_error_set_custom_msg(nullptr, "Invalid UTF-8 string");
		if (ustr) {
			efree(ustr);
		}
		return false;
	}

	UBreakIterator *bi = grapheme_get_break_iterator(&ustatus);

	if (U_FAILURE(ustatus)) {
		intl_error_set_code(nullptr, ustatus);
		intl_error_set_custom_msg(nullptr, "Error creating grapheme break iterator");
		efree(ustr);
		return false;
	}

	ubrk_setText(bi, ustr, ulen, &ustatus);

	if (U_FAILURE(ustatus)) {
		intl_error_set_code(nullptr, ustatus);
		intl_error_set_custom_msg(nullptr, "Error setting up grapheme break iterator");
		ubrk_close(bi);
		efree(ustr);
		return false;
	}

	size_t graphemes = 0;
	int32_t upos1 = 0, upos2 = 0;

	for (int32_t pos = ubrk_next(bi); pos != UBRK_DONE && graphemes < limit; pos = ubrk_next(bi)) {
		graphemes++;
		if (graphemes == prefix1) {
			upos1 = pos;
		}
		if (graphemes == prefix2) {
			upos2 = pos;
		}
	}

	ubrk_close(bi);

	*bytes1 = upos1 ? grapheme_str_pad_utf8_offset(str, ustr, upos1) : 0;
	*bytes2 = upos2 ? grapheme_str_pad_utf8_offset(str, ustr, upos2) : 0;
	*count = graphemes;
	efree(ustr);
	return true;
}
/* }}} */

/* {{{ Writes full_copies copies of the padding string followed by its first remaining_bytes bytes. */
static char *grapheme_str_pad_fill(char *buffer, const zend_string *pad, size_t full_copies, size_t remaining_bytes)
{
	if (full_copies > 0) {
		size_t full_bytes = full_copies * ZSTR_LEN(pad);
		if (ZSTR_LEN(pad) == 1) {
			memset(buffer, ZSTR_VAL(pad)[0], full_bytes);
			buffer += full_bytes;
		} else {
			const char *start = buffer;
			const char *end = buffer + full_bytes;
			buffer = (char *) zend_mempcpy(buffer, ZSTR_VAL(pad), ZSTR_LEN(pad));

			/* Double the filled area on each iteration, like mb_str_pad(). */
			while (buffer < end) {
				size_t len = MIN((size_t) (buffer - start), (size_t) (end - buffer));
				buffer = (char *) zend_mempcpy(buffer, start, len);
			}
		}
	}
	return (char *) zend_mempcpy(buffer, ZSTR_VAL(pad), remaining_bytes);
}
/* }}} */

/* {{{ Pad a string to a certain length, counted in grapheme clusters, with another string */
U_CFUNC PHP_FUNCTION(grapheme_str_pad)
{
	zend_string *input, *pad = ZSTR_CHAR(' ');
	zend_long pad_to_length;
	zend_long pad_type_val = PHP_STR_PAD_RIGHT;

	ZEND_PARSE_PARAMETERS_START(2, 4)
		Z_PARAM_STR(input)
		Z_PARAM_LONG(pad_to_length)
		Z_PARAM_OPTIONAL
		Z_PARAM_STR(pad)
		Z_PARAM_LONG(pad_type_val)
	ZEND_PARSE_PARAMETERS_END();

	intl_error_reset(nullptr);

	/* Counting stops past pad_to_length: a longer input is returned unchanged anyway. */
	size_t input_length, unused;
	if (!grapheme_str_pad_measure(input, pad_to_length < 0 ? 0 : (size_t) pad_to_length + 1, &input_length,
			0, &unused, 0, &unused)) {
		RETURN_FALSE;
	}

	if (pad_to_length < 0 || (size_t) pad_to_length <= input_length) {
		RETURN_STR_COPY(input);
	}

	if (ZSTR_LEN(pad) == 0) {
		zend_argument_must_not_be_empty_error(3);
		RETURN_THROWS();
	}

	if (pad_type_val < PHP_STR_PAD_LEFT || pad_type_val > PHP_STR_PAD_BOTH) {
		zend_argument_value_error(4, "must be STR_PAD_LEFT, STR_PAD_RIGHT, or STR_PAD_BOTH");
		RETURN_THROWS();
	}

	size_t num_pad_graphemes = (size_t) pad_to_length - input_length;
	size_t left_pad = 0, right_pad = 0;
	switch (pad_type_val) {
		case PHP_STR_PAD_RIGHT:
			right_pad = num_pad_graphemes;
			break;
		case PHP_STR_PAD_LEFT:
			left_pad = num_pad_graphemes;
			break;
		case PHP_STR_PAD_BOTH:
			left_pad = num_pad_graphemes / 2;
			right_pad = num_pad_graphemes - left_pad;
			break;
	}

	/* Only the first MAX(left_pad, right_pad) clusters of the padding string can be needed. If it has
	 * that many, a prefix of it is enough on each side; otherwise it is repeated. */
	size_t pad_length, left_remaining_bytes, right_remaining_bytes;
	size_t full_left_copies = 0, full_right_copies = 0;
	if (!grapheme_str_pad_measure(pad, MAX(left_pad, right_pad), &pad_length,
			left_pad, &left_remaining_bytes, right_pad, &right_remaining_bytes)) {
		RETURN_FALSE;
	}
	if (pad_length < MAX(left_pad, right_pad)) {
		full_left_copies = left_pad / pad_length;
		full_right_copies = right_pad / pad_length;
		if (!grapheme_str_pad_measure(pad, pad_length, &unused,
				left_pad % pad_length, &left_remaining_bytes, right_pad % pad_length, &right_remaining_bytes)) {
			RETURN_FALSE;
		}
	}

	if (UNEXPECTED(full_left_copies > (ZSTR_MAX_LEN - left_remaining_bytes) / ZSTR_LEN(pad)
		|| full_right_copies > (ZSTR_MAX_LEN - right_remaining_bytes) / ZSTR_LEN(pad))) {
		goto overflow;
	}

	{
		size_t left_bytes = full_left_copies * ZSTR_LEN(pad) + left_remaining_bytes;
		size_t right_bytes = full_right_copies * ZSTR_LEN(pad) + right_remaining_bytes;

		if (UNEXPECTED(left_bytes > ZSTR_MAX_LEN - right_bytes
			|| ZSTR_LEN(input) > ZSTR_MAX_LEN - left_bytes - right_bytes)) {
			goto overflow;
		}

		zend_string *result = zend_string_safe_falloc(1, ZSTR_LEN(input), left_bytes + right_bytes, false, /* fallible */ true);
		if (UNEXPECTED(!result)) {
			RETURN_OOM();
		}
		char *buffer = ZSTR_VAL(result);

		buffer = grapheme_str_pad_fill(buffer, pad, full_left_copies, left_remaining_bytes);
		memcpy(buffer, ZSTR_VAL(input), ZSTR_LEN(input));
		buffer += ZSTR_LEN(input);
		buffer = grapheme_str_pad_fill(buffer, pad, full_right_copies, right_remaining_bytes);
		*buffer = '\0';

		RETURN_NEW_STR(result);
	}

overflow:
	zend_throw_error(nullptr, "String size overflow");
	RETURN_THROWS();
}
/* }}} */

U_CFUNC PHP_FUNCTION(grapheme_strrev)
{
	zend_string *string;
	UText *ut = nullptr;
	UErrorCode ustatus = U_ZERO_ERROR;
	UBreakIterator *bi;
	char *pstr, *p;
	zend_string *ret;
	int32_t pos, current;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(string)
	ZEND_PARSE_PARAMETERS_END();

	if (ZSTR_LEN(string) == 0) {
		RETURN_EMPTY_STRING();
	}

	pstr = ZSTR_VAL(string);
	ut = utext_openUTF8(ut, pstr, ZSTR_LEN(string), &ustatus);

	if (U_FAILURE(ustatus)) {
		intl_error_set_code(nullptr, ustatus);
		intl_error_set_custom_msg(nullptr, "Error opening UTF-8 text");

		RETVAL_FALSE;
		goto close;
	}

	bi = nullptr;
	ustatus = U_ZERO_ERROR;

	bi = grapheme_get_break_iterator(&ustatus);
	ret = zend_string_alloc(ZSTR_LEN(string), 0);
	p = ZSTR_VAL(ret) + ZSTR_LEN(ret);

	ubrk_setUText(bi, ut, &ustatus);
	current = ubrk_first(bi);
	while (current != UBRK_DONE && (pos = ubrk_next(bi)) != UBRK_DONE) {
		size_t len = pos - current;
		p -= len;
		memcpy(p, pstr + current, len);
		current = pos;
	}
	ZSTR_VAL(ret)[ZSTR_LEN(ret)] = '\0';
	RETVAL_NEW_STR(ret);
	ubrk_close(bi);
close:
	utext_close(ut);
}

/* }}} */

enum grapheme_trim_mode {
	GRAPHEME_LTRIM = 1,
	GRAPHEME_RTRIM = 2,
	GRAPHEME_BOTH_TRIM = 3,
};

/* {{{ Validate that str is well-formed UTF-8 within ICU's int32_t length limit. */
static bool grapheme_trim_validate_utf8(zend_string *str, uint32_t arg_num, const char *arg_name)
{
	if (UNEXPECTED(ZSTR_LEN(str) > INT32_MAX)) {
		char msg[96];
		snprintf(msg, sizeof(msg), "Argument #%u ($%s) exceeds maximum length", arg_num, arg_name);
		intl_error_set(nullptr, U_BUFFER_OVERFLOW_ERROR, msg);
		return false;
	}

	if (ZSTR_LEN(str) == 0 || ZSTR_IS_VALID_UTF8(str)) {
		return true;
	}

	int32_t dst_len = 0;
	UErrorCode status = U_ZERO_ERROR;
	u_strFromUTF8(nullptr, 0, &dst_len, ZSTR_VAL(str), static_cast<int32_t>(ZSTR_LEN(str)), &status);

	if (status != U_BUFFER_OVERFLOW_ERROR && status != U_ZERO_ERROR && status != U_STRING_NOT_TERMINATED_WARNING) {
		char msg[96];
		snprintf(msg, sizeof(msg), "Invalid UTF-8 in argument #%u ($%s)", arg_num, arg_name);
		intl_error_set(nullptr, status, msg);
		return false;
	}

	if (!ZSTR_IS_INTERNED(str)) {
		GC_ADD_FLAGS(str, IS_STR_VALID_UTF8);
	}

	return true;
}
/* }}} */

/* {{{ Check whether a byte slice contains only ASCII bytes (< 0x80). */
static bool grapheme_trim_is_ascii(const char *s, size_t len)
{
	const unsigned char *p = reinterpret_cast<const unsigned char *>(s);
	for (size_t i = 0; i < len; i++) {
		if (p[i] >= 0x80) {
			return false;
		}
	}
	return true;
}
/* }}} */

/* {{{ Normalize a single UTF-8 grapheme cluster to NFC UTF-8 for canonical equivalence matching.
 * If heap_buf is non-null on return, the caller must free it with efree(). */
static bool grapheme_trim_normalize_cluster_nfc(
	const UNormalizer2 *nfc,
	const char *cluster,
	size_t len,
	const char **out_ptr,
	size_t *out_len,
	char **heap_buf,
	UErrorCode *status)
{
	*heap_buf = nullptr;

	if (grapheme_trim_is_ascii(cluster, len)) {
		*out_ptr = cluster;
		*out_len = len;
		return true;
	}

	UChar ubuf_stack[64];
	UChar *ubuf = ubuf_stack;
	int32_t ulen = 0;
	UErrorCode st = U_ZERO_ERROR;

	u_strFromUTF8(ubuf_stack, 64, &ulen, cluster, static_cast<int32_t>(len), &st);
	if (st == U_BUFFER_OVERFLOW_ERROR) {
		ubuf = static_cast<UChar *>(safe_emalloc(static_cast<size_t>(ulen), sizeof(UChar), 0));
		st = U_ZERO_ERROR;
		u_strFromUTF8(ubuf, ulen, nullptr, cluster, static_cast<int32_t>(len), &st);
	} else if (st == U_STRING_NOT_TERMINATED_WARNING) {
		st = U_ZERO_ERROR;
	}

	if (U_FAILURE(st)) {
		if (ubuf != ubuf_stack) {
			efree(ubuf);
		}
		*status = st;
		return false;
	}

	st = U_ZERO_ERROR;
	UBool already_nfc = unorm2_isNormalized(nfc, ubuf, ulen, &st);
	if (U_FAILURE(st)) {
		if (ubuf != ubuf_stack) {
			efree(ubuf);
		}
		*status = st;
		return false;
	}

	if (already_nfc) {
		if (ubuf != ubuf_stack) {
			efree(ubuf);
		}
		*out_ptr = cluster;
		*out_len = len;
		return true;
	}

	UChar nfc_stack[64];
	UChar *nfc_buf = nfc_stack;
	st = U_ZERO_ERROR;
	int32_t nfc_len = unorm2_normalize(nfc, ubuf, ulen, nfc_stack, 64, &st);
	if (st == U_BUFFER_OVERFLOW_ERROR) {
		nfc_buf = static_cast<UChar *>(safe_emalloc(static_cast<size_t>(nfc_len), sizeof(UChar), 0));
		st = U_ZERO_ERROR;
		unorm2_normalize(nfc, ubuf, ulen, nfc_buf, nfc_len, &st);
	} else if (st == U_STRING_NOT_TERMINATED_WARNING) {
		st = U_ZERO_ERROR;
	}

	if (ubuf != ubuf_stack) {
		efree(ubuf);
	}

	if (U_FAILURE(st)) {
		if (nfc_buf != nfc_stack) {
			efree(nfc_buf);
		}
		*status = st;
		return false;
	}

	int32_t utf8_len = 0;
	st = U_ZERO_ERROR;
	u_strToUTF8(nullptr, 0, &utf8_len, nfc_buf, nfc_len, &st);
	if (st != U_BUFFER_OVERFLOW_ERROR && st != U_ZERO_ERROR && st != U_STRING_NOT_TERMINATED_WARNING) {
		if (nfc_buf != nfc_stack) {
			efree(nfc_buf);
		}
		*status = st;
		return false;
	}

	if (UNEXPECTED(utf8_len < 0)) {
		if (nfc_buf != nfc_stack) {
			efree(nfc_buf);
		}
		*status = U_BUFFER_OVERFLOW_ERROR;
		return false;
	}

	char *res = static_cast<char *>(safe_emalloc(static_cast<size_t>(utf8_len), 1, 0));
	st = U_ZERO_ERROR;
	u_strToUTF8(res, utf8_len, nullptr, nfc_buf, nfc_len, &st);
	if (st == U_STRING_NOT_TERMINATED_WARNING) {
		st = U_ZERO_ERROR;
	}

	if (nfc_buf != nfc_stack) {
		efree(nfc_buf);
	}

	if (U_FAILURE(st)) {
		efree(res);
		*status = st;
		return false;
	}

	*heap_buf = res;
	*out_ptr = res;
	*out_len = static_cast<size_t>(utf8_len);
	return true;
}
/* }}} */

/* {{{ Match a grapheme cluster against the 27-element default trimming set (closed under NFC). */
static bool grapheme_is_default_trim_cluster(const char *cluster, size_t len)
{
	const unsigned char *s = reinterpret_cast<const unsigned char *>(cluster);

	switch (len) {
		case 1:
			switch (s[0]) {
				case 0x00: /* U+0000 NULL */
				case 0x09: /* U+0009 CHARACTER TABULATION */
				case 0x0A: /* U+000A LINE FEED */
				case 0x0B: /* U+000B LINE TABULATION */
				case 0x0C: /* U+000C FORM FEED */
				case 0x0D: /* U+000D CARRIAGE RETURN */
				case 0x20: /* U+0020 SPACE */
					return true;
				default:
					return false;
			}
		case 2:
			/* "\r\n" (CRLF), U+0085 (NEL), U+00A0 (NBSP) */
			return (s[0] == 0x0D && s[1] == 0x0A)
				|| (s[0] == 0xC2 && (s[1] == 0x85 || s[1] == 0xA0));
		case 3:
			if (s[0] == 0xE1) {
				/* U+1680 OGHAM SPACE MARK */
				return s[1] == 0x9A && s[2] == 0x80;
			}
			if (s[0] == 0xE2) {
				if (s[1] == 0x80) {
					/* U+2000..U+200A, U+2028, U+2029, U+202F */
					return (s[2] >= 0x80 && s[2] <= 0x8A)
						|| s[2] == 0xA8
						|| s[2] == 0xA9
						|| s[2] == 0xAF;
				}
				/* U+205F MEDIUM MATHEMATICAL SPACE */
				return s[1] == 0x81 && s[2] == 0x9F;
			}
			/* U+3000 IDEOGRAPHIC SPACE */
			return s[0] == 0xE3 && s[1] == 0x80 && s[2] == 0x80;
		default:
			return false;
	}
}
/* }}} */

/* {{{ Check whether a grapheme cluster belongs to the active trimming set. */
static bool grapheme_trim_cluster_matches(
	const char *cluster,
	size_t len,
	const HashTable *trim_set,
	const UNormalizer2 *nfc,
	UErrorCode *status)
{
	if (trim_set == nullptr) {
		return grapheme_is_default_trim_cluster(cluster, len);
	}

	const char *norm_ptr = nullptr;
	size_t norm_len = 0;
	char *heap_buf = nullptr;

	if (!grapheme_trim_normalize_cluster_nfc(nfc, cluster, len, &norm_ptr, &norm_len, &heap_buf, status)) {
		return false;
	}

	bool matched = zend_hash_str_exists(trim_set, norm_ptr, norm_len);
	if (heap_buf != nullptr) {
		efree(heap_buf);
	}
	return matched;
}
/* }}} */

/* {{{ Validate and build the NFC-normalized trimming set from $characters.
 * On failure, throws a ValueError or sets an intl error and returns false;
 * trim_set is only initialized on true return. */
static bool grapheme_trim_build_set(
	HashTable *characters,
	UBreakIterator *bi,
	const UNormalizer2 **nfc_out,
	HashTable *trim_set)
{
	UErrorCode ustatus = U_ZERO_ERROR;
	const UNormalizer2 *nfc = unorm2_getNFCInstance(&ustatus);
	if (U_FAILURE(ustatus) || nfc == nullptr) {
		intl_error_set(nullptr, U_FAILURE(ustatus) ? ustatus : U_INTERNAL_PROGRAM_ERROR, "Failed to get NFC normalizer");
		return false;
	}

	zend_hash_init(trim_set, zend_hash_num_elements(characters), nullptr, nullptr, false);

	zval *entry;
	ZEND_HASH_FOREACH_VAL(characters, entry) {
		ZVAL_DEREF(entry);
		zend_string *elem = Z_STR_P(entry);

		if (!grapheme_trim_validate_utf8(elem, 2, "characters")) {
			zend_hash_destroy(trim_set);
			return false;
		}

		if (ZSTR_LEN(elem) == 0) {
			zend_argument_value_error(2, "must only contain single extended grapheme clusters");
			zend_hash_destroy(trim_set);
			return false;
		}

		const char *pelem = ZSTR_VAL(elem);
		ustatus = U_ZERO_ERROR;
		UText *ut = utext_openUTF8(nullptr, pelem, static_cast<int64_t>(ZSTR_LEN(elem)), &ustatus);
		if (U_FAILURE(ustatus)) {
			utext_close(ut);
			intl_error_set(nullptr, ustatus, "Error opening UTF-8 text for argument #2 ($characters)");
			zend_hash_destroy(trim_set);
			return false;
		}

		ustatus = U_ZERO_ERROR;
		ubrk_setUText(bi, ut, &ustatus);
		if (U_FAILURE(ustatus)) {
			utext_close(ut);
			intl_error_set(nullptr, ustatus, "Error setting break iterator text for argument #2 ($characters)");
			zend_hash_destroy(trim_set);
			return false;
		}

		int32_t cur = ubrk_first(bi);
		int32_t next = (cur != UBRK_DONE) ? ubrk_next(bi) : UBRK_DONE;
		utext_close(ut);

		if (next == UBRK_DONE || static_cast<size_t>(next) != ZSTR_LEN(elem)) {
			zend_argument_value_error(2, "must only contain single extended grapheme clusters");
			zend_hash_destroy(trim_set);
			return false;
		}

		const char *norm_ptr = nullptr;
		size_t norm_len = 0;
		char *heap_buf = nullptr;
		ustatus = U_ZERO_ERROR;
		if (!grapheme_trim_normalize_cluster_nfc(nfc, pelem, ZSTR_LEN(elem), &norm_ptr, &norm_len, &heap_buf, &ustatus)) {
			intl_error_set(nullptr, ustatus, "Error normalizing element in argument #2 ($characters)");
			zend_hash_destroy(trim_set);
			return false;
		}

		zend_hash_str_add_empty_element(trim_set, norm_ptr, norm_len);
		if (heap_buf != nullptr) {
			efree(heap_buf);
		}
	} ZEND_HASH_FOREACH_END();

	*nfc_out = nfc;
	return true;
}
/* }}} */

/* {{{ Shared implementation for grapheme_trim(), grapheme_ltrim(), and grapheme_rtrim(). */
static void php_grapheme_trim(INTERNAL_FUNCTION_PARAMETERS, enum grapheme_trim_mode mode)
{
	zend_string *string;
	HashTable *characters = nullptr;

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_STR(string)
		Z_PARAM_OPTIONAL
		Z_PARAM_ARRAY_HT_OR_NULL(characters)
	ZEND_PARSE_PARAMETERS_END();

	if (characters != nullptr) {
		zval *entry;
		ZEND_HASH_FOREACH_VAL(characters, entry) {
			ZVAL_DEREF(entry);
			if (Z_TYPE_P(entry) != IS_STRING) {
				zend_argument_type_error(2, "must only contain string values");
				RETURN_THROWS();
			}
		} ZEND_HASH_FOREACH_END();
	}

	if (!grapheme_trim_validate_utf8(string, 1, "string")) {
		RETURN_FALSE;
	}

	if (characters != nullptr && zend_hash_num_elements(characters) == 0) {
		if (ZSTR_LEN(string) == 0) {
			RETURN_EMPTY_STRING();
		}
		RETURN_STR_COPY(string);
	}

	if (characters == nullptr && ZSTR_LEN(string) == 0) {
		RETURN_EMPTY_STRING();
	}

	UErrorCode ustatus = U_ZERO_ERROR;
	UBreakIterator *bi = grapheme_get_break_iterator(&ustatus);
	if (U_FAILURE(ustatus) || bi == nullptr) {
		intl_error_set(nullptr, U_FAILURE(ustatus) ? ustatus : U_INTERNAL_PROGRAM_ERROR, "Failed to get break iterator");
		if (bi != nullptr) {
			ubrk_close(bi);
		}
		RETURN_FALSE;
	}

	const UNormalizer2 *nfc = nullptr;
	HashTable trim_set;
	const HashTable *active_set = nullptr;

	if (characters != nullptr) {
		if (!grapheme_trim_build_set(characters, bi, &nfc, &trim_set)) {
			ubrk_close(bi);
			if (EG(exception)) {
				RETURN_THROWS();
			}
			RETURN_FALSE;
		}
		active_set = &trim_set;
	}

	if (ZSTR_LEN(string) == 0) {
		if (active_set != nullptr) {
			zend_hash_destroy(&trim_set);
		}
		ubrk_close(bi);
		RETURN_EMPTY_STRING();
	}

	const char *pstr = ZSTR_VAL(string);
	ustatus = U_ZERO_ERROR;
	UText *ut = utext_openUTF8(nullptr, pstr, static_cast<int64_t>(ZSTR_LEN(string)), &ustatus);
	if (U_FAILURE(ustatus)) {
		utext_close(ut);
		intl_error_set(nullptr, ustatus, "Error opening UTF-8 text for argument #1 ($string)");
		if (active_set != nullptr) {
			zend_hash_destroy(&trim_set);
		}
		ubrk_close(bi);
		RETURN_FALSE;
	}

	ustatus = U_ZERO_ERROR;
	ubrk_setUText(bi, ut, &ustatus);
	if (U_FAILURE(ustatus)) {
		intl_error_set(nullptr, ustatus, "Error setting break iterator text for argument #1 ($string)");
		RETVAL_FALSE;
		goto cleanup;
	}

	{
		int32_t str_len = static_cast<int32_t>(ZSTR_LEN(string));
		int32_t trim_start = 0;
		int32_t trim_end = str_len;

		if (mode & GRAPHEME_LTRIM) {
			int32_t cur = ubrk_first(bi);
			while (cur != UBRK_DONE) {
				int32_t next = ubrk_next(bi);
				if (next == UBRK_DONE) {
					break;
				}
				ustatus = U_ZERO_ERROR;
				bool matched = grapheme_trim_cluster_matches(pstr + cur, static_cast<size_t>(next - cur), active_set, nfc, &ustatus);
				if (UNEXPECTED(U_FAILURE(ustatus))) {
					intl_error_set(nullptr, ustatus, "Error normalizing cluster in argument #1 ($string)");
					RETVAL_FALSE;
					goto cleanup;
				}
				if (matched) {
					trim_start = next;
					cur = next;
				} else {
					break;
				}
			}
		}

		if ((mode & GRAPHEME_RTRIM) && trim_start < trim_end) {
			int32_t cur = ubrk_last(bi);
			while (cur != UBRK_DONE && cur > trim_start) {
				int32_t prev = ubrk_previous(bi);
				if (prev == UBRK_DONE || prev < trim_start) {
					break;
				}
				ustatus = U_ZERO_ERROR;
				bool matched = grapheme_trim_cluster_matches(pstr + prev, static_cast<size_t>(cur - prev), active_set, nfc, &ustatus);
				if (UNEXPECTED(U_FAILURE(ustatus))) {
					intl_error_set(nullptr, ustatus, "Error normalizing cluster in argument #1 ($string)");
					RETVAL_FALSE;
					goto cleanup;
				}
				if (matched) {
					trim_end = prev;
					cur = prev;
				} else {
					break;
				}
			}
		}

		if (trim_start == 0 && trim_end == str_len) {
			RETVAL_STR_COPY(string);
		} else if (trim_start >= trim_end) {
			RETVAL_EMPTY_STRING();
		} else {
			RETVAL_STRINGL(pstr + trim_start, static_cast<size_t>(trim_end - trim_start));
		}
	}

cleanup:
	utext_close(ut);
	if (active_set != nullptr) {
		zend_hash_destroy(&trim_set);
	}
	ubrk_close(bi);
}
/* }}} */

/* {{{ Strip whitespace (or other grapheme clusters) from the beginning and end of a string */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_trim)
{
	php_grapheme_trim(INTERNAL_FUNCTION_PARAM_PASSTHRU, GRAPHEME_BOTH_TRIM);
}
/* }}} */

/* {{{ Strip whitespace (or other grapheme clusters) from the beginning of a string */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_ltrim)
{
	php_grapheme_trim(INTERNAL_FUNCTION_PARAM_PASSTHRU, GRAPHEME_LTRIM);
}
/* }}} */

/* {{{ Strip whitespace (or other grapheme clusters) from the end of a string */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(grapheme_rtrim)
{
	php_grapheme_trim(INTERNAL_FUNCTION_PARAM_PASSTHRU, GRAPHEME_RTRIM);
}
/* }}} */
