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
   | Author: Stig Sæther Bakken <ssb@php.net>                             |
   +----------------------------------------------------------------------+
 */

#include <stdio.h>
#include <sys/types.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "php.h"
#include "php_versioning.h"

/* {{{ php_canonicalize_version() */

static char *
php_canonicalize_version_ex(const char *version, size_t len)
{
	char *buf = safe_emalloc(len * 2, sizeof(char), 1), *q, lp, lq;
	const char *p, *end = version + len;

	if (len == 0) {
		*buf = '\0';
		return buf;
	}

	p = version;
	q = buf;
	*q++ = lp = *p++;
	if (lp == '\0') {
		q[-1] = '.';
	}

	while (p < end) {
/*  s/[-_+]/./g;
 *  s/([^\d\.])([^\D\.])/$1.$2/g;
 *  s/([^\D\.])([^\d\.])/$1.$2/g;
 */
#define isdig(x) (isdigit((unsigned char)(x))&&(x)!='.')
#define isndig(x) (!isdigit((unsigned char)(x))&&(x)!='.')
#define isspecialver(x) ((x)=='-'||(x)=='_'||(x)=='+')

		lq = *(q - 1);
		if (*p == '\0' || isspecialver(*p)) {
			if (lq != '.') {
				*q++ = '.';
			}
		} else if ((isndig(lp) && isdig(*p)) || (isdig(lp) && isndig(*p))) {
			if (lq != '.') {
				*q++ = '.';
			}
			*q++ = *p;
		} else if (!isalnum((unsigned char)*p)) {
			if (lq != '.') {
				*q++ = '.';
			}
		} else {
			*q++ = *p;
		}
		lp = *p++;
	}

	/* Check if the last component is empty (i.e. the last character is a dot)
	 * and remove it if it is. */
	if (*(q - 1) == '.') {
		*(q - 1) = '\0';
	} else {
		*q = '\0';
	}

	return buf;
}

PHPAPI char *
php_canonicalize_version(const char *version)
{
	return php_canonicalize_version_ex(version, strlen(version));
}

/* }}} */
/* {{{ compare_special_version_forms() */

typedef struct {
	const char *name;
	uint8_t name_len;
	int order;
} special_forms_t;

static int compare_special_version_forms(char *form1, char *form2)
{
	int found1 = -1, found2 = -1;
	special_forms_t special_forms[11] = {
		{ZEND_STRL("dev"), 0},
		{ZEND_STRL("alpha"), 1},
		{ZEND_STRL("a"), 1},
		{ZEND_STRL("beta"), 2},
		{ZEND_STRL("b"), 2},
		{ZEND_STRL("RC"), 3},
		{ZEND_STRL("rc"), 3},
		{ZEND_STRL("#"), 4},
		{ZEND_STRL("pl"), 5},
		{ZEND_STRL("p"), 5},
		{NULL, 0, 0},
	};
	special_forms_t *pp;

	for (pp = special_forms; pp && pp->name; pp++) {
		if (strncmp(form1, pp->name, pp->name_len) == 0) {
			found1 = pp->order;
			break;
		}
	}
	for (pp = special_forms; pp && pp->name; pp++) {
		if (strncmp(form2, pp->name, pp->name_len) == 0) {
			found2 = pp->order;
			break;
		}
	}
	return ZEND_NORMALIZE_BOOL(found1 - found2);
}

/* }}} */

static int compare_numeric_version_forms(const char *num1, const char *num2)
{
	while (*num1 == '0') {
		num1++;
	}
	while (*num2 == '0') {
		num2++;
	}

	size_t len1 = strspn(num1, "0123456789");
	size_t len2 = strspn(num2, "0123456789");

	if (len1 != len2) {
		return ZEND_THREEWAY_COMPARE(len1, len2);
	}

	return ZEND_NORMALIZE_BOOL(memcmp(num1, num2, len1));
}

/* {{{ php_version_compare() */

static char *php_prepare_version_for_compare(const char *version, size_t len)
{
	if (version[0] != '#') {
		return php_canonicalize_version_ex(version, len);
	}

	/* Keep #-prefixed components verbatim, using NUL as a component separator. */
	char *buf = emalloc(len + 1);
	char *q = buf;
	*q++ = '#';
	for (size_t i = 1; i < len; i++) {
		if (version[i] == '\0') {
			continue;
		}
		if (version[i - 1] == '\0' && q[-1] != '.' && version[i] != '.') {
			*q++ = '.';
		}
		*q++ = version[i];
	}
	*q = '\0';
	return buf;
}

PHPAPI int
php_version_compare_ex(const char *orig_ver1, size_t ver1_len, const char *orig_ver2, size_t ver2_len)
{
	char *ver1;
	char *ver2;
	char *p1, *p2, *n1, *n2;
	int compare = 0;

	if (ver1_len == 0 || ver2_len == 0) {
		return ZEND_THREEWAY_COMPARE(ver1_len, ver2_len);
	}
	ver1 = php_prepare_version_for_compare(orig_ver1, ver1_len);
	ver2 = php_prepare_version_for_compare(orig_ver2, ver2_len);
	if (!*ver1 || !*ver2) {
		compare = ZEND_THREEWAY_COMPARE(*ver1 != '\0', *ver2 != '\0');
		efree(ver1);
		efree(ver2);
		return compare;
	}
	p1 = n1 = ver1;
	p2 = n2 = ver2;
	while (*p1 && *p2 && n1 && n2) {
		if ((n1 = strchr(p1, '.')) != NULL) {
			*n1 = '\0';
		}
		if ((n2 = strchr(p2, '.')) != NULL) {
			*n2 = '\0';
		}
		if (isdigit((unsigned char)*p1) && isdigit((unsigned char)*p2)) {
			/* compare element numerically */
			compare = compare_numeric_version_forms(p1, p2);
		} else if (!isdigit((unsigned char)*p1) && !isdigit((unsigned char)*p2)) {
			/* compare element names */
			compare = compare_special_version_forms(p1, p2);
		} else {
			/* mix of names and numbers */
			if (isdigit((unsigned char)*p1)) {
				compare = compare_special_version_forms("#N#", p2);
			} else {
				compare = compare_special_version_forms(p1, "#N#");
			}
		}
		if (compare != 0) {
			break;
		}
		if (n1 != NULL) {
			p1 = n1 + 1;
		}
		if (n2 != NULL) {
			p2 = n2 + 1;
		}
	}
	if (compare == 0) {
		if (n1 != NULL) {
			if (isdigit((unsigned char)*p1)) {
				compare = 1;
			} else {
				compare = php_version_compare(p1, "#N#");
			}
		} else if (n2 != NULL) {
			if (isdigit((unsigned char)*p2)) {
				compare = -1;
			} else {
				compare = php_version_compare("#N#", p2);
			}
		}
	}
	efree(ver1);
	efree(ver2);
	return compare;
}

PHPAPI int
php_version_compare(const char *orig_ver1, const char *orig_ver2)
{
	return php_version_compare_ex(orig_ver1, strlen(orig_ver1), orig_ver2, strlen(orig_ver2));
}

/* }}} */
/* {{{ Compares two "PHP-standardized" version number strings */

PHP_FUNCTION(version_compare)
{
	char *v1, *v2;
	zend_string *op = NULL;
	size_t v1_len, v2_len;
	int compare;

	ZEND_PARSE_PARAMETERS_START(2, 3)
		Z_PARAM_STRING(v1, v1_len)
		Z_PARAM_STRING(v2, v2_len)
		Z_PARAM_OPTIONAL
		Z_PARAM_STR_OR_NULL(op)
	ZEND_PARSE_PARAMETERS_END();

	compare = php_version_compare_ex(v1, v1_len, v2, v2_len);
	if (!op) {
		RETURN_LONG(compare);
	}
	if (zend_string_equals_literal(op, "<") || zend_string_equals_literal(op, "lt")) {
		RETURN_BOOL(compare == -1);
	}
	if (zend_string_equals_literal(op, "<=") || zend_string_equals_literal(op, "le")) {
		RETURN_BOOL(compare != 1);
	}
	if (zend_string_equals_literal(op, ">") || zend_string_equals_literal(op, "gt")) {
		RETURN_BOOL(compare == 1);
	}
	if (zend_string_equals_literal(op, ">=") || zend_string_equals_literal(op, "ge")) {
		RETURN_BOOL(compare != -1);
	}
	if (zend_string_equals_literal(op, "==") || zend_string_equals_literal(op, "=") || zend_string_equals_literal(op, "eq")) {
		RETURN_BOOL(compare == 0);
	}
	if (zend_string_equals_literal(op, "!=") || zend_string_equals_literal(op, "<>") || zend_string_equals_literal(op, "ne")) {
		RETURN_BOOL(compare != 0);
	}

	zend_argument_value_error(3, "must be a valid comparison operator");
}

/* }}} */
