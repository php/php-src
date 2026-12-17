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
   | Author: Pierre A. Joye <pierre@php.net>                              |
   |         Gustavo Lopes  <cataphract@php.net>                          |
   +----------------------------------------------------------------------+
 */

/* {{{ includes */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "../intl_cppshims.h"

#include <unicode/idna.h>
#include <unicode/bytestream.h>
#include <unicode/stringpiece.h>
#include <unicode/ustring.h>

#include <memory>

#include "../php_intl.h"

#include "idn.h"

#include "intl_error.h"
/* }}} */

using icu::CheckedArrayByteSink;
using icu::IDNA;
using icu::IDNAInfo;
using icu::StringPiece;

enum {
	INTL_IDN_TO_ASCII = 0,
	INTL_IDN_TO_UTF8
};

/* like INTL_CHECK_STATUS, but as a function and varying the name of the func */
static zend_result php_intl_idn_check_status(UErrorCode err, const char *msg)
{
	intl_error_set_code(NULL, err);
	if (UNEXPECTED(U_FAILURE(err))) {
		intl_error_set_custom_msg(NULL, msg);
		return FAILURE;
	}

	return SUCCESS;
}

static void php_intl_idn_to_46(INTERNAL_FUNCTION_PARAMETERS,
		const zend_string *domain, uint32_t option, int mode, zval *idna_info)
{
	UErrorCode	  status = U_ZERO_ERROR;
	int32_t		  len;
	int32_t       buffer_capac;
	zend_string	  *buffer;
	IDNAInfo	  info;

	std::unique_ptr<IDNA> uts46(IDNA::createUTS46Instance(option, status));
	if (UNEXPECTED(php_intl_idn_check_status(status, "failed to open UIDNA instance") == FAILURE)) {
		RETURN_FALSE;
	}

	StringPiece name(ZSTR_VAL(domain), static_cast<int32_t>(ZSTR_LEN(domain)));

	buffer_capac = mode == INTL_IDN_TO_ASCII ? 255 : 252*4;
	buffer = zend_string_alloc(buffer_capac, 0);
	CheckedArrayByteSink sink(ZSTR_VAL(buffer), buffer_capac);
	if (mode == INTL_IDN_TO_ASCII) {
		uts46->nameToASCII_UTF8(name, sink, info, status);
	} else {
		uts46->nameToUnicodeUTF8(name, sink, info, status);
	}
	len = sink.NumberOfBytesAppended();
	if (UNEXPECTED(len >= buffer_capac || php_intl_idn_check_status(status, "failed to convert name") == FAILURE)) {
		zend_string_efree(buffer);
		RETURN_FALSE;
	}

	ZSTR_VAL(buffer)[len] = '\0';
	ZSTR_LEN(buffer) = len;

	if (idna_info) {
		add_assoc_str_ex(idna_info, "result", sizeof("result")-1, zend_string_copy(buffer));
		add_assoc_bool_ex(idna_info, "isTransitionalDifferent",
				sizeof("isTransitionalDifferent")-1, info.isTransitionalDifferent());
		add_assoc_long_ex(idna_info, "errors", sizeof("errors")-1, (zend_long)info.getErrors());
	}

	if (info.getErrors() == 0) {
		RETVAL_STR(buffer);
	} else {
		zend_string_release_ex(buffer, false);
		RETVAL_FALSE;
	}
}

static void php_intl_idn_handoff(INTERNAL_FUNCTION_PARAMETERS, int mode)
{
	zend_string *domain;
	zend_long option = UIDNA_DEFAULT,
	variant = INTL_IDN_VARIANT_UTS46;
	zval *idna_info = NULL;

	intl_error_reset(NULL);

	ZEND_PARSE_PARAMETERS_START(1, 4)
		Z_PARAM_STR(domain)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(option)
		Z_PARAM_LONG(variant)
		Z_PARAM_ZVAL(idna_info)
	ZEND_PARSE_PARAMETERS_END();

	if (ZSTR_LEN(domain) == 0) {
		zend_argument_must_not_be_empty_error(1);
		RETURN_THROWS();
	}
	if (UNEXPECTED(ZSTR_LEN(domain) > INT32_MAX - 1)) {
		zend_argument_value_error(1, "must be less than %" PRId32 " bytes", INT32_MAX);
		RETURN_THROWS();
	}
	if (variant != INTL_IDN_VARIANT_UTS46) {
		zend_argument_value_error(3, "must be INTL_IDNA_VARIANT_UTS46");
		RETURN_THROWS();
	}
	/* don't check options; it wasn't checked before */

	if (idna_info != NULL) {
		idna_info = zend_try_array_init(idna_info);
		if (UNEXPECTED(!idna_info)) {
			RETURN_THROWS();
		}
	}

	php_intl_idn_to_46(INTERNAL_FUNCTION_PARAM_PASSTHRU, domain, (uint32_t)option, mode, idna_info);
}

/* {{{ Converts an Unicode domain to ASCII representation, as defined in the IDNA RFC */
U_CFUNC PHP_FUNCTION(idn_to_ascii)
{
	php_intl_idn_handoff(INTERNAL_FUNCTION_PARAM_PASSTHRU, INTL_IDN_TO_ASCII);
}
/* }}} */


/* {{{ Converts an ASCII representation of the domain to Unicode (UTF-8), as defined in the IDNA RFC */
U_CFUNC PHP_FUNCTION(idn_to_utf8)
{
	php_intl_idn_handoff(INTERNAL_FUNCTION_PARAM_PASSTHRU, INTL_IDN_TO_UTF8);
}
/* }}} */
