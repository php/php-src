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
   | Authors: Gustavo Lopes <cataphract@php.net>                          |
   +----------------------------------------------------------------------+
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#if __cplusplus >= 201703L
#include <string_view>
#include <unicode/unistr.h>
#endif

#include <memory>

#include <unicode/strenum.h>
#include <unicode/translit.h>
#include "../intl_convertcpp.h"

#include "php_intl.h"
#include "intl_data.h"
#include "intl_convert.h"
#include "transliterator.h"
#include "transliterator_class.h"

#include <zend_exceptions.h>

static int create_transliterator( const char *str_id, size_t str_id_len, zend_long direction, zval *object )
{
	Transliterator_object *to;
	UnicodeString         ustr_id;
	Transliterator        *utrans;
	UParseError           parse_error;

	intl_error_reset( nullptr );

	if( ( direction != TRANSLITERATOR_FORWARD ) && (direction != TRANSLITERATOR_REVERSE ) )
	{
		zend_argument_value_error(2, "must be either Transliterator::FORWARD or Transliterator::REVERSE");
		return FAILURE;
	}

	object_init_ex( object, Transliterator_ce_ptr );
	TRANSLITERATOR_METHOD_FETCH_OBJECT_NO_CHECK; /* fetch zend object from zval "object" into "to" */

	/* Convert transliterator id to UTF-16 */
	intl_stringFromChar( ustr_id, const_cast<char *>( str_id ), str_id_len, TRANSLITERATOR_ERROR_CODE_P( to ) );
	if( U_FAILURE( TRANSLITERATOR_ERROR_CODE( to ) ) )
	{
		intl_error_set_code( nullptr, TRANSLITERATOR_ERROR_CODE( to ) );
		intl_error_set_custom_msg( nullptr, "String conversion of id to UTF-16 failed");
		zval_ptr_dtor( object );
		return FAILURE;
	}

	/* Open ICU Transliterator. */
	utrans = Transliterator::createInstance( ustr_id, (UTransDirection ) direction,
		parse_error, TRANSLITERATOR_ERROR_CODE( to ) );

	if( U_FAILURE( TRANSLITERATOR_ERROR_CODE( to ) ) )
	{
		char *buf = nullptr;
		intl_error_set_code( nullptr, TRANSLITERATOR_ERROR_CODE( to ) );
		spprintf( &buf, 0, "unable to open ICU transliterator"
			" with id \"%s\"", str_id );
		if( buf == nullptr ) {
			intl_error_set_custom_msg(nullptr, "unable to open ICU transliterator");
		}
		else
		{
			intl_error_set_custom_msg(nullptr, buf);
			efree( buf );
		}
		zval_ptr_dtor( object );
		return FAILURE;
	}

	transliterator_object_construct( object, utrans, TRANSLITERATOR_ERROR_CODE_P( to ) );
	/* no need to close the transliterator manually on construction error */
	if( U_FAILURE( TRANSLITERATOR_ERROR_CODE( to ) ) )
	{
		intl_error_set_code( nullptr, TRANSLITERATOR_ERROR_CODE( to ) );
		intl_error_set_custom_msg(nullptr, "internal constructor call failed");
		zval_ptr_dtor( object );
		return FAILURE;
	}

	return SUCCESS;
}

/* {{{ Opens a transliterator by id. */
U_CFUNC PHP_FUNCTION( transliterator_create )
{
	char     *str_id;
	size_t    str_id_len;
	zend_long direction   = TRANSLITERATOR_FORWARD;
	int res;

	TRANSLITERATOR_METHOD_INIT_VARS;

	(void) to; /* unused */

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_STRING(str_id, str_id_len)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(direction)
	ZEND_PARSE_PARAMETERS_END();

	object = return_value;
	res = create_transliterator( str_id, str_id_len, direction, object );
	if( res == FAILURE )
		RETURN_NULL();

	/* success, leave return_value as it is (set by create_transliterator) */
}
/* }}} */

/* {{{ Opens a transliterator by id. */
U_CFUNC PHP_FUNCTION( transliterator_create_from_rules )
{
	char		    *str_rules;
	size_t          str_rules_len;
	UnicodeString   ustr_rules;
	zend_long       direction      = TRANSLITERATOR_FORWARD;
	UParseError     parse_error;
	Transliterator  *utrans;
	TRANSLITERATOR_METHOD_INIT_VARS;

	ZEND_PARSE_PARAMETERS_START(1, 2)
		Z_PARAM_STRING(str_rules, str_rules_len)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(direction)
	ZEND_PARSE_PARAMETERS_END();

	if( ( direction != TRANSLITERATOR_FORWARD ) && (direction != TRANSLITERATOR_REVERSE ) )
	{
		zend_argument_value_error(2, "must be either Transliterator::FORWARD or Transliterator::REVERSE");
		RETURN_THROWS();
	}

	object = return_value;
	object_init_ex( object, Transliterator_ce_ptr );
	TRANSLITERATOR_METHOD_FETCH_OBJECT_NO_CHECK;

	intl_stringFromChar( ustr_rules, str_rules, str_rules_len, TRANSLITERATOR_ERROR_CODE_P( to ) );
	/* (I'm not a big fan of non-obvious flow control macros ).
	 * This one checks the error value, destroys object and returns false */
	INTL_METHOD_CHECK_STATUS_OR_NULL( to, "String conversion of rules to UTF-16 failed" );

	/* Open ICU Transliterator. */
	utrans = Transliterator::createFromRules( UNICODE_STRING_SIMPLE( "RulesTransPHP" ), ustr_rules,
		(UTransDirection ) direction, parse_error, TRANSLITERATOR_ERROR_CODE( to ) );

	intl_error_set_code( nullptr, INTL_DATA_ERROR_CODE( to ) );
	if( U_FAILURE( INTL_DATA_ERROR_CODE( to ) ) )
	{
		char *msg = nullptr;
		smart_str parse_error_str;
		parse_error_str = intl_parse_error_to_string( &parse_error );
		spprintf( &msg, 0, "unable to "
			"create ICU transliterator from rules (%s)", parse_error_str.s? ZSTR_VAL(parse_error_str.s) : "" );
		smart_str_free( &parse_error_str );
		if( msg != nullptr )
		{
			intl_errors_set_custom_msg( INTL_DATA_ERROR_P( to ), msg);
			efree( msg );
		}
		zval_ptr_dtor( return_value );
		RETURN_NULL();
	}
	transliterator_object_construct( object, utrans, TRANSLITERATOR_ERROR_CODE_P( to ) );
	/* no need to close the transliterator manually on construction error */
	INTL_METHOD_CHECK_STATUS_OR_NULL( to, "internal constructor call failed" );
}
/* }}} */

/* {{{ Opens the inverse transliterator transliterator. */
U_CFUNC PHP_FUNCTION( transliterator_create_inverse )
{
	Transliterator_object *to_orig;
	Transliterator        *utrans;
	TRANSLITERATOR_METHOD_INIT_VARS;

	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "O",
		&object, Transliterator_ce_ptr ) == FAILURE )
	{
		RETURN_THROWS();
	}

	TRANSLITERATOR_METHOD_FETCH_OBJECT;
	to_orig = to;

	object = return_value;
	object_init_ex( object, Transliterator_ce_ptr );
	TRANSLITERATOR_METHOD_FETCH_OBJECT_NO_CHECK; /* change "to" into new object (from "object" ) */

	utrans = to_orig->utrans->createInverse( TRANSLITERATOR_ERROR_CODE( to ) );
	INTL_METHOD_CHECK_STATUS_OR_NULL( to, "could not create "
		"inverse ICU transliterator" );
	transliterator_object_construct( object, utrans, TRANSLITERATOR_ERROR_CODE_P( to ) );
	/* no need to close the transliterator manually on construction error */
	INTL_METHOD_CHECK_STATUS_OR_NULL( to, "internal constructor call failed" );
}
/* }}} */

/* {{{ Export the rules used to recreate a transliterator. */
U_CFUNC PHP_FUNCTION( transliterator_to_rules )
{
	bool escape_unprintable = false;
	TRANSLITERATOR_METHOD_INIT_VARS;

	if (zend_parse_method_parameters(ZEND_NUM_ARGS(), getThis(), "O|b",
			&object, Transliterator_ce_ptr, &escape_unprintable) == FAILURE) {
		RETURN_THROWS();
	}

	TRANSLITERATOR_METHOD_FETCH_OBJECT;

	UnicodeString rules;
	to->utrans->toRules(rules, escape_unprintable);

	zend_string *u8str = intl_charFromString(rules, TRANSLITERATOR_ERROR_CODE_P(to));
	if (!u8str) {
		if (U_SUCCESS(TRANSLITERATOR_ERROR_CODE(to))) {
			TRANSLITERATOR_ERROR_CODE(to) = U_MEMORY_ALLOCATION_ERROR;
		}
		INTL_METHOD_CHECK_STATUS(to, "Failed to export transliterator rules");
	}
	RETURN_STR(u8str);
}
/* }}} */

/* {{{ Return an array with the registered transliterator IDs. */
PHP_INTL_FUNCTION_WITH_ERROR_RESET(transliterator_list_ids)
{
	const UnicodeString *elem;
	int32_t		        count;
	UErrorCode	        status = U_ZERO_ERROR;

	ZEND_PARSE_PARAMETERS_NONE();

	std::unique_ptr<icu::StringEnumeration> en( Transliterator::getAvailableIDs( status ) );
	INTL_CHECK_STATUS( status,
		"Failed to obtain registered transliterators" );

	count = en->count( status );
	if( U_FAILURE( status ) )
	{
		count = 0;
		status = U_ZERO_ERROR;
	}

	array_init_size( return_value, count );
	while( (elem = en->snext( status )) )
	{
		zend_string *el = intl_charFromString( *elem, &status );

		if( !el )
		{
			break;
		}
		else
		{
			add_next_index_str( return_value, el);
		}
	}

	intl_error_set_code( nullptr, status );
	if( U_FAILURE( status ) )
	{
		zend_array_destroy( Z_ARR_P(return_value) );
		RETVAL_FALSE;
		intl_error_set_custom_msg( nullptr,
			"Failed to build array of registered transliterators");
	}
}
/* }}} */

/* {{{ Transliterate a string. */
U_CFUNC PHP_FUNCTION( transliterator_transliterate )
{
	char	    *str;
	size_t	    str_len;
	zend_string *u8str		= nullptr;
	zend_long	start		= 0,
				limit		= -1;
	bool		is_method;
	zval 		tmp_object;
	TRANSLITERATOR_METHOD_INIT_VARS;

	object = getThis();
	is_method = object != NULL;

	ZVAL_UNDEF(&tmp_object);

	if (!is_method) {
		/* in non-OOP version, accept both a transliterator and a string */
		zend_string *arg1_str;
		zend_object *arg1_obj;

		ZEND_PARSE_PARAMETERS_START(2, 4)
			Z_PARAM_OBJ_OF_CLASS_OR_STR(arg1_obj, Transliterator_ce_ptr, arg1_str)
			Z_PARAM_STRING(str, str_len)
			Z_PARAM_OPTIONAL
			Z_PARAM_LONG(start)
			Z_PARAM_LONG(limit)
		ZEND_PARSE_PARAMETERS_END();

		if (arg1_str) { /* not a transliterator object as first argument */
			int res;
			object = &tmp_object;
			res = create_transliterator(ZSTR_VAL(arg1_str), ZSTR_LEN(arg1_str), TRANSLITERATOR_FORWARD, object);
			if( res == FAILURE )
			{
				if (!EG(exception)) {
					zend_string *message = intl_error_get_message( nullptr );
					php_error_docref(nullptr, E_WARNING, "Could not create transliterator with ID \"%s\" (%s)", ZSTR_VAL(arg1_str), ZSTR_VAL(message) );
					zend_string_free( message );
				}
				ZVAL_UNDEF(&tmp_object);
				/* don't set U_ILLEGAL_ARGUMENT_ERROR to allow fetching of inner error */
				goto cleanup;
			}
		} else {
			ZVAL_OBJ_COPY(&tmp_object, arg1_obj);
			object = &tmp_object;
		}
	} else if(zend_parse_parameters( ZEND_NUM_ARGS(), "s|ll", &str, &str_len, &start, &limit) == FAILURE) {
		RETURN_THROWS();
	}

	if (UNEXPECTED(limit < -1)) {
		zend_argument_value_error(is_method ? 3 : 4, "must be greater than or equal to -1");
		goto cleanup_object;
	}

	if (UNEXPECTED(start < 0)) {
		zend_argument_value_error(is_method ? 2 : 3, "must be greater than or equal to 0");
		goto cleanup_object;
	}

	if (UNEXPECTED(limit != -1 && start > limit)) {
		zend_argument_value_error(is_method ? 2 : 3, "must be less than or equal to argument #%d ($end)", is_method ? 3 : 4);
		goto cleanup_object;
	}

	/* end argument parsing/validation */

	TRANSLITERATOR_METHOD_FETCH_OBJECT_NO_CHECK;
	if( to->utrans == nullptr )
	{
		zend_throw_error( nullptr, "Found unconstructed transliterator" );
		goto cleanup_object;
	}

	{
		UnicodeString ustr;

		intl_stringFromChar(ustr, str, str_len, TRANSLITERATOR_ERROR_CODE_P(to));
		INTL_METHOD_CHECK_STATUS_OR_GOTO(to, "String conversion of string to UTF-16 failed", cleanup_object);

		if (UNEXPECTED((start > ustr.length()) || ((limit != -1) && (limit > ustr.length()))))
		{
			char *msg;
			spprintf( &msg, 0,
				"Neither \"start\" nor the \"end\" "
				"arguments can exceed the number of UTF-16 code units "
				"(in this case, %d)", (int) ustr.length() );
			if(msg != nullptr )
			{
				intl_errors_set(TRANSLITERATOR_ERROR_P(to), U_ILLEGAL_ARGUMENT_ERROR, msg);
				efree( msg );
			}
			goto cleanup;
		}

		to->utrans->transliterate( ustr, (int32_t) start,
			limit == -1 ? ustr.length() : (int32_t) limit );

		if( UNEXPECTED( ustr.isBogus() ) )
		{
			intl_errors_set(TRANSLITERATOR_ERROR_P(to), U_MEMORY_ALLOCATION_ERROR, "transliteration failed");
			goto cleanup;
		}

		u8str = intl_convert_utf16_to_utf8( ustr.getBuffer(), ustr.length(), TRANSLITERATOR_ERROR_CODE_P( to ) );
		INTL_METHOD_CHECK_STATUS_OR_GOTO(to, "Error converting value to UTF-8", cleanup_object);
	}

cleanup:
	if( u8str ) {
		RETVAL_STR( u8str );
	}
	else
	{
		RETVAL_FALSE;
	}

cleanup_object:
	zval_ptr_dtor( &tmp_object );
}
/* }}} */

U_CFUNC PHP_METHOD( Transliterator, __construct )
{
	/* this constructor shouldn't be called as it's private */
	zend_throw_exception( nullptr,
		"An object of this type cannot be created with the new operator.",
		0 );
}

/* {{{ Get the last error code for this transliterator. */
U_CFUNC PHP_FUNCTION( transliterator_get_error_code )
{
	TRANSLITERATOR_METHOD_INIT_VARS

	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "O",
		&object, Transliterator_ce_ptr ) == FAILURE )
	{
		RETURN_THROWS();
	}

	/* Fetch the object (without resetting its last error code ). */
	to = Z_INTL_TRANSLITERATOR_P( object );

	RETURN_LONG( (zend_long) TRANSLITERATOR_ERROR_CODE( to ) );
}
/* }}} */


/* {{{ Get the last error message for this transliterator. */
U_CFUNC PHP_FUNCTION( transliterator_get_error_message )
{
	zend_string* message = nullptr;
	TRANSLITERATOR_METHOD_INIT_VARS

	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "O",
		&object, Transliterator_ce_ptr ) == FAILURE )
	{
		RETURN_THROWS();
	}


	/* Fetch the object (without resetting its last error code ). */
	to = Z_INTL_TRANSLITERATOR_P( object );

	/* Return last error message. */
	message = intl_error_get_message( TRANSLITERATOR_ERROR_P( to ) );
	RETURN_STR( message );
}
/* }}} */
