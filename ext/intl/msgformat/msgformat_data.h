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

#ifndef MSG_FORMAT_DATA_H
#define MSG_FORMAT_DATA_H

#include <php.h>

#include "../intl_error.h"

#ifdef __cplusplus
#include <unicode/msgfmt.h>
using icu::MessageFormat;
U_NAMESPACE_BEGIN
class TimeZone;
U_NAMESPACE_END
typedef icu::TimeZone MessageFormatTimeZone;
#else
typedef void MessageFormat;
typedef void MessageFormatTimeZone;
#endif

typedef struct {
	// error hangling
	intl_error      error;

	// formatter handling
	MessageFormat *umsgf;
	char*			orig_format;
	zend_ulong		orig_format_len;
	HashTable*		arg_types;
	int				tz_set; /* if we've already the time zone in sub-formats */
	MessageFormatTimeZone *tz; /* icu::TimeZone in use, owned; NULL means PHP's default time zone, taken on the next format() */
	bool			tz_explicit; /* tz was set with setTimeZone(), rather than kept from the default */
} msgformat_data;

void msgformat_data_init( msgformat_data* mf_data );
void msgformat_data_free( msgformat_data* mf_data );

#ifdef MSG_FORMAT_QUOTE_APOS
int msgformat_fix_quotes(UChar **spattern, uint32_t *spattern_len, UErrorCode *ec);
#endif

#endif // MSG_FORMAT_DATA_H
