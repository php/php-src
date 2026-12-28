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
   | Authors: Stanislav Malyshev <stas@zend.com>                          |
   +----------------------------------------------------------------------+
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <memory>

#include <unicode/msgfmt.h>
#include <unicode/timezone.h>

#include "php_intl.h"
#include "msgformat_class.h"
#include "msgformat_data.h"
#include "intl_convert.h"

#include <unicode/ustring.h>

#define USE_TIMEZONE_POINTER
#include "../timezone/timezone_class.h"

/* {{{ Get the time zone used for date and time arguments. */
U_CFUNC PHP_METHOD(MessageFormatter, getTimeZone)
{
	MSG_FORMAT_METHOD_INIT_VARS;

	ZEND_PARSE_PARAMETERS_NONE();

	object = ZEND_THIS;
	MSG_FORMAT_METHOD_FETCH_OBJECT;

	TimeZone *tz;
	if (mfo->mf_data.tz != nullptr) {
		tz = mfo->mf_data.tz->clone();
		if (UNEXPECTED(tz == nullptr)) {
			intl_errors_set(INTL_DATA_ERROR_P(mfo), U_MEMORY_ALLOCATION_ERROR,
				"Out of memory when cloning time zone");
			RETURN_FALSE;
		}
	} else {
		tz = timezone_process_timezone_argument(nullptr, nullptr, INTL_DATA_ERROR_P(mfo), 1);
		if (tz == nullptr) {
			RETURN_FALSE;
		}
	}

	timezone_object_construct(tz, return_value, 1);
}
/* }}} */

/* {{{ Set the time zone used for date and time arguments. */
U_CFUNC PHP_METHOD(MessageFormatter, setTimeZone)
{
	zend_object *timezone_object = nullptr;
	zend_string *timezone_string = nullptr;
	TimeZone *tz = nullptr;

	MSG_FORMAT_METHOD_INIT_VARS;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJ_OR_STR_OR_NULL(timezone_object, timezone_string)
	ZEND_PARSE_PARAMETERS_END();

	object = ZEND_THIS;
	MSG_FORMAT_METHOD_FETCH_OBJECT;

	/* null means PHP's default time zone, which is resolved when formatting. */
	if (timezone_object != nullptr || timezone_string != nullptr) {
		tz = timezone_process_timezone_argument(timezone_object, timezone_string,
			INTL_DATA_ERROR_P(mfo), 1);
		if (tz == nullptr) {
			RETURN_FALSE;
		}
	}

	if (mfo->mf_data.tz != nullptr) {
		delete mfo->mf_data.tz;
	}
	mfo->mf_data.tz = tz;
	mfo->mf_data.tz_explicit = tz != nullptr;
	mfo->mf_data.tz_set = 0;

	RETURN_TRUE;
}
/* }}} */

/* {{{ Get formatter pattern. */
U_CFUNC PHP_FUNCTION( msgfmt_get_pattern )
{
	MSG_FORMAT_METHOD_INIT_VARS;

	/* Parse parameters. */
	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "O", &object, MessageFormatter_ce_ptr ) == FAILURE )
	{
		RETURN_THROWS();
	}

	/* Fetch the object. */
	MSG_FORMAT_METHOD_FETCH_OBJECT;

	if(mfo->mf_data.orig_format) {
		RETURN_STRINGL(mfo->mf_data.orig_format, mfo->mf_data.orig_format_len);
	}

	RETURN_FALSE;
}
/* }}} */

/* {{{ Set formatter pattern. */
U_CFUNC PHP_FUNCTION( msgfmt_set_pattern )
{
	char*       value = nullptr;
	size_t      value_len = 0;
	int32_t     spattern_len = 0;
	UChar*	    spattern  = nullptr;
	UParseError spattern_error = {0};
	MSG_FORMAT_METHOD_INIT_VARS;

	/* Parse parameters. */
	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "Os",
		&object, MessageFormatter_ce_ptr, &value, &value_len ) == FAILURE )
	{
		RETURN_THROWS();
	}

	MSG_FORMAT_METHOD_FETCH_OBJECT;

	/* Convert given pattern to UTF-16. */
	intl_convert_utf8_to_utf16(&spattern, &spattern_len, value, value_len, &INTL_DATA_ERROR_CODE(mfo));
	INTL_METHOD_CHECK_STATUS(mfo, "Error converting pattern to UTF-16" );

#ifdef MSG_FORMAT_QUOTE_APOS
	if(msgformat_fix_quotes(&spattern, &spattern_len, &INTL_DATA_ERROR_CODE(mfo)) != SUCCESS) {
		intl_error_set( nullptr, U_INVALID_FORMAT_ERROR,
			"msgfmt_set_pattern: error converting pattern to quote-friendly format", 0 );
		RETURN_FALSE;
	}
#endif

	MessageFormat *mf = MSG_FORMAT_OBJECT(mfo);
	std::unique_ptr<MessageFormat> new_mf(static_cast<MessageFormat *>(mf->clone()));
	if (!new_mf) {
		INTL_DATA_ERROR_CODE(mfo) = U_MEMORY_ALLOCATION_ERROR;
	} else {
		new_mf->applyPattern(icu::UnicodeString(spattern, spattern_len), spattern_error, INTL_DATA_ERROR_CODE(mfo));
	}
	if (spattern) {
		efree(spattern);
	}
	if (U_FAILURE(INTL_DATA_ERROR_CODE(mfo))) {
		char *msg;
		spprintf(&msg, 0, "Error setting symbol value at line %d, offset %d", spattern_error.line, spattern_error.offset);
		intl_error_set_code(nullptr, INTL_DATA_ERROR_CODE(mfo));
		intl_errors_set_custom_msg(INTL_DATA_ERROR_P(mfo), msg);
		efree(msg);
		RETURN_FALSE;
	}

	delete mf;
	MSG_FORMAT_OBJECT(mfo) = new_mf.release();
	mfo->mf_data.tz_set = 0;
	/* Unless a time zone was set with setTimeZone(), forget the default that an earlier
	 * format() kept. The next format() takes the current one. */
	if (!mfo->mf_data.tz_explicit && mfo->mf_data.tz != nullptr) {
		delete mfo->mf_data.tz;
		mfo->mf_data.tz = nullptr;
	}
	if(mfo->mf_data.orig_format) {
		efree(mfo->mf_data.orig_format);
	}
	mfo->mf_data.orig_format = estrndup(value, value_len);
	mfo->mf_data.orig_format_len = value_len;
	/* invalidate cached format types */
	if (mfo->mf_data.arg_types) {
		zend_hash_destroy(mfo->mf_data.arg_types);
		efree(mfo->mf_data.arg_types);
		mfo->mf_data.arg_types = nullptr;
	}

	RETURN_TRUE;
}
/* }}} */

/* {{{ Get formatter locale. */
U_CFUNC PHP_FUNCTION( msgfmt_get_locale )
{
	MSG_FORMAT_METHOD_INIT_VARS;

	/* Parse parameters. */
	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "O",
		&object, MessageFormatter_ce_ptr ) == FAILURE )
	{
		RETURN_THROWS();
	}

	/* Fetch the object. */
	MSG_FORMAT_METHOD_FETCH_OBJECT;

	RETURN_STRING(MSG_FORMAT_OBJECT(mfo)->getLocale().getName());
}
/* }}} */
