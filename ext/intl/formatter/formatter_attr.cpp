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

#include <unicode/unum.h>
#include <unicode/compactdecimalformat.h>
#include <unicode/dcfmtsym.h>
#include <unicode/decimfmt.h>
#include <unicode/rbnf.h>
#include "../intl_convertcpp.h"
#include "formatter_class.h"

#include "php_intl.h"
#include "intl_convert.h"

using icu::CompactDecimalFormat;
using icu::DecimalFormat;
using icu::DecimalFormatSymbols;
using icu::RuleBasedNumberFormat;

static DecimalFormat *formatter_decimal_format(NumberFormat *nf)
{
	UClassID id = nf->getDynamicClassID();

	if (id == DecimalFormat::getStaticClassID() || id == CompactDecimalFormat::getStaticClassID()) {
		return static_cast<DecimalFormat *>(nf);
	}
	return nullptr;
}

static RuleBasedNumberFormat *formatter_rule_based_format(NumberFormat *nf)
{
	if (nf->getDynamicClassID() == RuleBasedNumberFormat::getStaticClassID()) {
		return static_cast<RuleBasedNumberFormat *>(nf);
	}
	return nullptr;
}

static int32_t formatter_get_attribute(NumberFormat *nf, UNumberFormatAttribute attribute)
{
	switch (attribute) {
		case UNUM_LENIENT_PARSE:
			return nf->isLenient();
#if U_ICU_VERSION_MAJOR_NUM >= 60
		case UNUM_MAX_INTEGER_DIGITS:
			return nf->getMaximumIntegerDigits();
		case UNUM_MIN_INTEGER_DIGITS:
		case UNUM_INTEGER_DIGITS:
			return nf->getMinimumIntegerDigits();
		case UNUM_MAX_FRACTION_DIGITS:
			return nf->getMaximumFractionDigits();
		case UNUM_MIN_FRACTION_DIGITS:
		case UNUM_FRACTION_DIGITS:
			return nf->getMinimumFractionDigits();
		case UNUM_ROUNDING_MODE:
			return nf->getRoundingMode();
#endif
		default:
			break;
	}

	const DecimalFormat *df = formatter_decimal_format(nf);
	if (df == nullptr) {
		return -1;
	}

	UErrorCode status = U_ZERO_ERROR;
	return df->getAttribute(attribute, status);
}

static void formatter_set_attribute(NumberFormat *nf, UNumberFormatAttribute attribute, int32_t value)
{
	switch (attribute) {
		case UNUM_LENIENT_PARSE:
			nf->setLenient(value != 0);
			return;
#if U_ICU_VERSION_MAJOR_NUM >= 60
		case UNUM_MAX_INTEGER_DIGITS:
			nf->setMaximumIntegerDigits(value);
			return;
		case UNUM_MIN_INTEGER_DIGITS:
			nf->setMinimumIntegerDigits(value);
			return;
		case UNUM_INTEGER_DIGITS:
			nf->setMinimumIntegerDigits(value);
			nf->setMaximumIntegerDigits(value);
			return;
		case UNUM_MAX_FRACTION_DIGITS:
			nf->setMaximumFractionDigits(value);
			return;
		case UNUM_MIN_FRACTION_DIGITS:
			nf->setMinimumFractionDigits(value);
			return;
		case UNUM_FRACTION_DIGITS:
			nf->setMinimumFractionDigits(value);
			nf->setMaximumFractionDigits(value);
			return;
		case UNUM_ROUNDING_MODE:
			nf->setRoundingMode(static_cast<NumberFormat::ERoundingMode>(value));
			return;
#endif
		default:
			break;
	}

	DecimalFormat *df = formatter_decimal_format(nf);
	if (df != nullptr) {
		UErrorCode status = U_ZERO_ERROR;
		df->setAttribute(attribute, value, status);
	}
}

/* {{{ Get formatter attribute value. */
U_CFUNC PHP_FUNCTION( numfmt_get_attribute )
{
	zend_long lattribute, value;
	FORMATTER_METHOD_INIT_VARS;

	/* Parse parameters. */
	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "Ol",
		&object, NumberFormatter_ce_ptr, &lattribute ) == FAILURE )
	{
		RETURN_THROWS();
	}

	UNumberFormatAttribute attribute = static_cast<UNumberFormatAttribute>(lattribute);

	/* Fetch the object. */
	FORMATTER_METHOD_FETCH_OBJECT;

	switch(lattribute) {
		case UNUM_PARSE_INT_ONLY:
		case UNUM_GROUPING_USED:
		case UNUM_DECIMAL_ALWAYS_SHOWN:
		case UNUM_MAX_INTEGER_DIGITS:
		case UNUM_MIN_INTEGER_DIGITS:
		case UNUM_INTEGER_DIGITS:
		case UNUM_MAX_FRACTION_DIGITS:
		case UNUM_MIN_FRACTION_DIGITS:
		case UNUM_FRACTION_DIGITS:
		case UNUM_GROUPING_SIZE:
		case UNUM_ROUNDING_MODE:
		case UNUM_FORMAT_WIDTH:
		case UNUM_PADDING_POSITION:
		case UNUM_SECONDARY_GROUPING_SIZE:
		case UNUM_SIGNIFICANT_DIGITS_USED:
		case UNUM_MIN_SIGNIFICANT_DIGITS:
		case UNUM_MAX_SIGNIFICANT_DIGITS:
		case UNUM_LENIENT_PARSE:
			value = formatter_get_attribute(FORMATTER_OBJECT(nfo), attribute);
			if(value == -1) {
				INTL_DATA_ERROR_CODE(nfo) = U_UNSUPPORTED_ERROR;
			} else {
				RETVAL_LONG(value);
			}
			break;
		case UNUM_MULTIPLIER:
		{
			/* -1 is a valid multiplier. */
			const DecimalFormat *df = formatter_decimal_format(FORMATTER_OBJECT(nfo));
			if (df == nullptr) {
				INTL_DATA_ERROR_CODE(nfo) = U_UNSUPPORTED_ERROR;
			} else {
				RETVAL_LONG(df->getMultiplier());
			}
			break;
		}
		case UNUM_ROUNDING_INCREMENT:
		{
			const DecimalFormat *df = formatter_decimal_format(FORMATTER_OBJECT(nfo));
			const double value_double = df != nullptr ? df->getRoundingIncrement() : -1.0;
			if(value_double == -1) {
				INTL_DATA_ERROR_CODE(nfo) = U_UNSUPPORTED_ERROR;
			} else {
				RETVAL_DOUBLE(value_double);
			}
		}
			break;
		default:
			INTL_DATA_ERROR_CODE(nfo) = U_UNSUPPORTED_ERROR;
			break;
	}

	INTL_METHOD_CHECK_STATUS( nfo, "Error getting attribute value" );
}
/* }}} */

/* {{{ Get formatter attribute value. */
U_CFUNC PHP_FUNCTION( numfmt_get_text_attribute )
{
	zend_long   lattribute;
	UnicodeString value;
	FORMATTER_METHOD_INIT_VARS;

	/* Parse parameters. */
	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "Ol",
		&object, NumberFormatter_ce_ptr, &lattribute ) == FAILURE )
	{
		RETURN_THROWS();
	}

	/* Fetch the object. */
	FORMATTER_METHOD_FETCH_OBJECT;

	const DecimalFormat *df = formatter_decimal_format(FORMATTER_OBJECT(nfo));
	const RuleBasedNumberFormat *rbnf = formatter_rule_based_format(FORMATTER_OBJECT(nfo));

	if (df != nullptr) {
		switch (lattribute) {
			case UNUM_POSITIVE_PREFIX:
				df->getPositivePrefix(value);
				break;
			case UNUM_POSITIVE_SUFFIX:
				df->getPositiveSuffix(value);
				break;
			case UNUM_NEGATIVE_PREFIX:
				df->getNegativePrefix(value);
				break;
			case UNUM_NEGATIVE_SUFFIX:
				df->getNegativeSuffix(value);
				break;
			case UNUM_PADDING_CHARACTER:
				value = df->getPadCharacterString();
				break;
			case UNUM_CURRENCY_CODE:
				value = UnicodeString(df->getCurrency());
				break;
			default:
				INTL_DATA_ERROR_CODE(nfo) = U_UNSUPPORTED_ERROR;
				break;
		}
	} else if (rbnf != nullptr && lattribute == UNUM_DEFAULT_RULESET) {
		value = rbnf->getDefaultRuleSetName();
	} else if (rbnf != nullptr && lattribute == UNUM_PUBLIC_RULESETS) {
		int32_t count = rbnf->getNumberOfRuleSetNames();
		for (int32_t i = 0; i < count; i++) {
			value += rbnf->getRuleSetName(i);
			value += static_cast<UChar>(0x3b);
		}
	} else {
		INTL_DATA_ERROR_CODE(nfo) = U_UNSUPPORTED_ERROR;
	}
	if (value.isBogus()) {
		INTL_DATA_ERROR_CODE(nfo) = U_ILLEGAL_ARGUMENT_ERROR;
	}
	INTL_METHOD_CHECK_STATUS( nfo, "Error getting attribute value" );

	zend_string *u8str = intl_charFromString(value, &INTL_DATA_ERROR_CODE(nfo));
	INTL_METHOD_CHECK_STATUS( nfo, "Error converting value to UTF-8" );
	RETVAL_STR(u8str);
}
/* }}} */

/* {{{ Get formatter attribute value. */
U_CFUNC PHP_FUNCTION( numfmt_set_attribute )
{
	zend_long lattribute;
	zval *value;
	FORMATTER_METHOD_INIT_VARS;

	/* Parse parameters. */
	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "Oln",
		&object, NumberFormatter_ce_ptr, &lattribute, &value ) == FAILURE)
	{
		RETURN_THROWS();
	}

	/* Fetch the object. */
	FORMATTER_METHOD_FETCH_OBJECT;

	UNumberFormatAttribute attribute = static_cast<UNumberFormatAttribute>(lattribute);

	switch(lattribute) {
		case UNUM_PARSE_INT_ONLY:
		case UNUM_GROUPING_USED:
		case UNUM_DECIMAL_ALWAYS_SHOWN:
		case UNUM_MAX_INTEGER_DIGITS:
		case UNUM_MIN_INTEGER_DIGITS:
		case UNUM_INTEGER_DIGITS:
		case UNUM_MAX_FRACTION_DIGITS:
		case UNUM_MIN_FRACTION_DIGITS:
		case UNUM_FRACTION_DIGITS:
		case UNUM_MULTIPLIER:
		case UNUM_GROUPING_SIZE:
		case UNUM_ROUNDING_MODE:
		case UNUM_FORMAT_WIDTH:
		case UNUM_PADDING_POSITION:
		case UNUM_SECONDARY_GROUPING_SIZE:
		case UNUM_SIGNIFICANT_DIGITS_USED:
		case UNUM_MIN_SIGNIFICANT_DIGITS:
		case UNUM_MAX_SIGNIFICANT_DIGITS:
		case UNUM_LENIENT_PARSE:
			formatter_set_attribute(FORMATTER_OBJECT(nfo), attribute, zval_get_long(value));
			break;
		case UNUM_ROUNDING_INCREMENT:
		{
			DecimalFormat *df = formatter_decimal_format(FORMATTER_OBJECT(nfo));
			if (df != nullptr) {
				df->setRoundingIncrement(zval_get_double(value));
			}
		}
			break;
		default:
			INTL_DATA_ERROR_CODE(nfo) = U_UNSUPPORTED_ERROR;
			break;
	}

	INTL_METHOD_CHECK_STATUS( nfo, "Error setting attribute value" );

	nfo->configuration_version++;
	RETURN_TRUE;
}
/* }}} */

/* {{{ Get formatter attribute value. */
U_CFUNC PHP_FUNCTION( numfmt_set_text_attribute )
{
	zend_long attribute;
	char *value;
	size_t len;
	FORMATTER_METHOD_INIT_VARS;

	/* Parse parameters. */
	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "Ols",
		&object, NumberFormatter_ce_ptr, &attribute, &value, &len ) == FAILURE)
	{
		RETURN_THROWS();
	}

	/* Fetch the object. */
	FORMATTER_METHOD_FETCH_OBJECT;

	/* Convert given attribute value to UTF-16. */
	UnicodeString svalue;
	intl_stringFromChar(svalue, value, len, &INTL_DATA_ERROR_CODE(nfo));
	INTL_METHOD_CHECK_STATUS( nfo, "Error converting attribute value to UTF-16" );

	/* Actually set new attribute value. */
	DecimalFormat *df = formatter_decimal_format(FORMATTER_OBJECT(nfo));
	RuleBasedNumberFormat *rbnf = formatter_rule_based_format(FORMATTER_OBJECT(nfo));

	if (df != nullptr) {
		switch (attribute) {
			case UNUM_POSITIVE_PREFIX:
				df->setPositivePrefix(svalue);
				break;
			case UNUM_POSITIVE_SUFFIX:
				df->setPositiveSuffix(svalue);
				break;
			case UNUM_NEGATIVE_PREFIX:
				df->setNegativePrefix(svalue);
				break;
			case UNUM_NEGATIVE_SUFFIX:
				df->setNegativeSuffix(svalue);
				break;
			case UNUM_PADDING_CHARACTER:
				df->setPadCharacter(svalue);
				break;
			case UNUM_CURRENCY_CODE:
				df->setCurrency(svalue.getTerminatedBuffer(), INTL_DATA_ERROR_CODE(nfo));
				break;
			default:
				INTL_DATA_ERROR_CODE(nfo) = U_UNSUPPORTED_ERROR;
				break;
		}
	} else if (rbnf != nullptr && attribute == UNUM_DEFAULT_RULESET) {
		rbnf->setDefaultRuleSet(svalue, INTL_DATA_ERROR_CODE(nfo));
	} else {
		INTL_DATA_ERROR_CODE(nfo) = U_UNSUPPORTED_ERROR;
	}
	INTL_METHOD_CHECK_STATUS( nfo, "Error setting text attribute" );

	nfo->configuration_version++;
	RETURN_TRUE;
}
/* }}} */

/* {{{ Get formatter symbol value. */
U_CFUNC PHP_FUNCTION( numfmt_get_symbol )
{
	zend_long lsymbol;
	UnicodeString value;
	FORMATTER_METHOD_INIT_VARS;

	/* Parse parameters. */
	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "Ol",
		&object, NumberFormatter_ce_ptr, &lsymbol ) == FAILURE )
	{
		RETURN_THROWS();
	}

	if (UNEXPECTED(lsymbol < 0 || lsymbol >= UNUM_FORMAT_SYMBOL_COUNT)) {
		intl_error_set( NULL, U_ILLEGAL_ARGUMENT_ERROR,	"invalid symbol value");
		RETURN_FALSE;
	}

	DecimalFormatSymbols::ENumberFormatSymbol symbol = static_cast<DecimalFormatSymbols::ENumberFormatSymbol>(lsymbol);

	/* Fetch the object. */
	FORMATTER_METHOD_FETCH_OBJECT;

	const DecimalFormat *df = formatter_decimal_format(FORMATTER_OBJECT(nfo));
	if (df != nullptr) {
		value = df->getDecimalFormatSymbols()->getSymbol(symbol);
	} else {
		INTL_DATA_ERROR_CODE(nfo) = U_UNSUPPORTED_ERROR;
	}
	if (value.isBogus()) {
		INTL_DATA_ERROR_CODE(nfo) = U_ILLEGAL_ARGUMENT_ERROR;
	}
	INTL_METHOD_CHECK_STATUS( nfo, "Error getting symbol value" );

	zend_string *u8str = intl_charFromString(value, &INTL_DATA_ERROR_CODE(nfo));
	INTL_METHOD_CHECK_STATUS( nfo, "Error converting value to UTF-8" );
	RETVAL_STR(u8str);
}
/* }}} */

/* {{{ Set formatter symbol value. */
U_CFUNC PHP_FUNCTION( numfmt_set_symbol )
{
	zend_long  lsymbol;
	char*      value     = NULL;
	size_t     value_len = 0;
	FORMATTER_METHOD_INIT_VARS;

	/* Parse parameters. */
	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "Ols",
		&object, NumberFormatter_ce_ptr, &lsymbol, &value, &value_len ) == FAILURE )
	{
		RETURN_THROWS();
	}

	if (UNEXPECTED(lsymbol < 0 || lsymbol >= UNUM_FORMAT_SYMBOL_COUNT)) {
		intl_error_set( NULL, U_ILLEGAL_ARGUMENT_ERROR,	"invalid symbol value");
		RETURN_FALSE;
	}

	DecimalFormatSymbols::ENumberFormatSymbol symbol = static_cast<DecimalFormatSymbols::ENumberFormatSymbol>(lsymbol);

	/* Fetch the object. */
	FORMATTER_METHOD_FETCH_OBJECT;

	/* Convert given symbol to UTF-16. */
	UnicodeString svalue;
	intl_stringFromChar(svalue, value, value_len, &INTL_DATA_ERROR_CODE(nfo));
	INTL_METHOD_CHECK_STATUS( nfo, "Error converting symbol value to UTF-16" );

	/* Actually set the symbol. */
	DecimalFormat *df = formatter_decimal_format(FORMATTER_OBJECT(nfo));
	if (df != nullptr) {
		DecimalFormatSymbols symbols(*df->getDecimalFormatSymbols());
		symbols.setSymbol(symbol, svalue);
		df->setDecimalFormatSymbols(symbols);
	} else {
		INTL_DATA_ERROR_CODE(nfo) = U_UNSUPPORTED_ERROR;
	}
	INTL_METHOD_CHECK_STATUS( nfo, "Error setting symbol value" );

	nfo->configuration_version++;
	RETURN_TRUE;
}
/* }}} */

/* {{{ Get formatter pattern. */
U_CFUNC PHP_FUNCTION( numfmt_get_pattern )
{
	UnicodeString value;
	FORMATTER_METHOD_INIT_VARS;

	/* Parse parameters. */
	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "O",
		&object, NumberFormatter_ce_ptr ) == FAILURE )
	{
		RETURN_THROWS();
	}

	/* Fetch the object. */
	FORMATTER_METHOD_FETCH_OBJECT;

	const DecimalFormat *df = formatter_decimal_format(FORMATTER_OBJECT(nfo));
	const RuleBasedNumberFormat *rbnf = formatter_rule_based_format(FORMATTER_OBJECT(nfo));

	if (df != nullptr) {
		df->toPattern(value);
	} else if (rbnf != nullptr) {
		value = rbnf->getRules();
	}
	if (value.isBogus()) {
		INTL_DATA_ERROR_CODE(nfo) = U_ILLEGAL_ARGUMENT_ERROR;
	}
	INTL_METHOD_CHECK_STATUS( nfo, "Error getting formatter pattern" );

	zend_string *u8str = intl_charFromString(value, &INTL_DATA_ERROR_CODE(nfo));
	INTL_METHOD_CHECK_STATUS( nfo, "Error converting value to UTF-8" );
	RETVAL_STR(u8str);
}
/* }}} */

/* {{{ Set formatter pattern. */
U_CFUNC PHP_FUNCTION( numfmt_set_pattern )
{
	char*       value = NULL;
	size_t      value_len = 0;
	UParseError spattern_error = {0};
	FORMATTER_METHOD_INIT_VARS;

	/* Parse parameters. */
	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "Os",
		&object, NumberFormatter_ce_ptr, &value, &value_len ) == FAILURE )
	{
		RETURN_THROWS();
	}

	FORMATTER_METHOD_FETCH_OBJECT;

	/* Convert given pattern to UTF-16. */
	UnicodeString svalue;
	intl_stringFromChar(svalue, value, value_len, &INTL_DATA_ERROR_CODE(nfo));
	INTL_METHOD_CHECK_STATUS( nfo, "Error converting pattern to UTF-16" );

	DecimalFormat *df = formatter_decimal_format(FORMATTER_OBJECT(nfo));
	if (df != nullptr) {
		df->applyPattern(svalue, spattern_error, INTL_DATA_ERROR_CODE(nfo));
	} else {
		INTL_DATA_ERROR_CODE(nfo) = U_UNSUPPORTED_ERROR;
	}
	if (U_FAILURE(INTL_DATA_ERROR_CODE(nfo))) {
		char *msg;
		spprintf(&msg, 0, "Error setting pattern value at line %d, offset %d", spattern_error.line, spattern_error.offset);
		intl_error_set_code(NULL, INTL_DATA_ERROR_CODE(nfo));
		intl_errors_set_custom_msg(INTL_DATA_ERROR_P(nfo), msg);
		efree(msg);
		RETURN_FALSE;
	}

	nfo->configuration_version++;
	RETURN_TRUE;
}
/* }}} */

/* {{{ Get formatter locale. */
U_CFUNC PHP_FUNCTION( numfmt_get_locale )
{
	zend_long type = ULOC_ACTUAL_LOCALE;
	FORMATTER_METHOD_INIT_VARS;

	/* Parse parameters. */
	if( zend_parse_method_parameters( ZEND_NUM_ARGS(), getThis(), "O|l",
		&object, NumberFormatter_ce_ptr, &type ) == FAILURE )
	{
		RETURN_THROWS();
	}

	/* Fetch the object. */
	FORMATTER_METHOD_FETCH_OBJECT;

	icu::Locale locale = FORMATTER_OBJECT(nfo)->getLocale(static_cast<ULocDataLocaleType>(type), INTL_DATA_ERROR_CODE(nfo));
	INTL_METHOD_CHECK_STATUS( nfo, "Error getting locale" );

	const char *loc = locale.getName();
	if (loc[0] == '\0') {
		loc = "root";
	}
	RETURN_STRING(loc);
}
/* }}} */
