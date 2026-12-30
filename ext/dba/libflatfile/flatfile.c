/*
   +----------------------------------------------------------------------+
   | Copyright (c) The PHP Group                                          |
   +----------------------------------------------------------------------+
   | This source file is subject to version 3.01 of the PHP license,      |
   | that is bundled with this package in the file LICENSE, and is        |
   | available through the world-wide-web at the following url:           |
   | https://www.php.net/license/3_01.txt                                 |
   | If you did not receive a copy of the PHP license and are unable to   |
   | obtain it through the world-wide-web, please send a note to          |
   | license@php.net so we can mail you a copy immediately.               |
   +----------------------------------------------------------------------+
   | Authors: Marcus Boerger <helly@php.net>                              |
   | based on ext/db/db.c by:                                             |
   |          Rasmus Lerdorf <rasmus@php.net>                             |
   |          Jim Winstead <jimw@php.net>                                 |
   +----------------------------------------------------------------------+
 */

/* $Id$ */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "php.h"
#include "php_globals.h"

#include <stdlib.h>
#include <string.h>
#include <errno.h>
#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif

#include "flatfile.h"

#define FLATFILE_BLOCK_SIZE 1024

/* Parse the length prefix in `buf` into `num` and grow `buf` to hold it.
 * atoi() narrows a malformed (e.g. negative) length to a huge size_t whose
 * `+ FLATFILE_BLOCK_SIZE` would overflow erealloc(); the macro yields true in
 * that case so the caller stops reading and the read stays within `buf_size`. */
#define FLATFILE_GROW_BUF(num, buf, buf_size) ( \
	(num) = atoi(buf), \
	(num) >= (buf_size) && ( \
		(num) > SIZE_MAX - FLATFILE_BLOCK_SIZE \
		|| ((buf) = erealloc((buf), (buf_size) = (num) + FLATFILE_BLOCK_SIZE), 0) \
	) \
)

/* Read a newline-terminated line of up to maxlen - 1 bytes into buf.
 * Returns 1 if a line was read, 0 on clean EOF, -1 on read error. */
static int flatfile_gets(php_stream *fp, char *buf, size_t maxlen) {
	size_t len = 0;

	while (len + 1 < maxlen) {
		char c;
		ssize_t ret = php_stream_read(fp, &c, 1);
		if (ret < 0) {
			return -1;
		}
		if (ret == 0) {
			break;
		}
		buf[len++] = c;
		if (c == '\n') {
			break;
		}
	}
	if (len == 0) {
		return 0;
	}
	buf[len] = '\0';
	return 1;
}

/*
 * ret = -1 means that database was opened for read-only
 * ret = 0  success
 * ret = 1  key already exists - nothing done
 */

/* {{{ flatfile_store */
int flatfile_store(flatfile *dba, datum key_datum, datum value_datum, int mode) {
	if (mode == FLATFILE_INSERT) {
		int found = flatfile_findkey(dba, key_datum);
		if (found != 0) {
			return found > 0 ? 1 : -1;
		}
		php_stream_seek(dba->fp, 0L, SEEK_END);
		php_stream_printf(dba->fp, "%zu\n", key_datum.dsize);
		php_stream_flush(dba->fp);
		if (php_stream_write(dba->fp, key_datum.dptr, key_datum.dsize) < key_datum.dsize) {
			return -1;
		}
		php_stream_printf(dba->fp, "%zu\n", value_datum.dsize);
		php_stream_flush(dba->fp);
		if (php_stream_write(dba->fp, value_datum.dptr, value_datum.dsize) < value_datum.dsize) {
			return -1;
		}
	} else { /* FLATFILE_REPLACE */
		if (flatfile_delete(dba, key_datum) < 0) {
			return -1;
		}
		php_stream_seek(dba->fp, 0L, SEEK_END);
		php_stream_printf(dba->fp, "%zu\n", key_datum.dsize);
		php_stream_flush(dba->fp);
		if (php_stream_write(dba->fp, key_datum.dptr, key_datum.dsize) < key_datum.dsize) {
			return -1;
		}
		php_stream_printf(dba->fp, "%zu\n", value_datum.dsize);
		if (php_stream_write(dba->fp, value_datum.dptr, value_datum.dsize) < value_datum.dsize) {
			return -1;
		}
	}

	php_stream_flush(dba->fp);
	return 0;
}
/* }}} */

/* {{{ flatfile_fetch */
datum flatfile_fetch(flatfile *dba, datum key_datum) {
	datum value_datum = {NULL, 0};
	char buf[16];

	if (flatfile_findkey(dba, key_datum) == 1) {
		if (flatfile_gets(dba->fp, buf, sizeof(buf)) == 1) {
			value_datum.dsize = atoi(buf);
			value_datum.dptr = safe_emalloc(value_datum.dsize, 1, 1);
			ssize_t read = php_stream_read(dba->fp, value_datum.dptr, value_datum.dsize);
			if (read < 0) {
				efree(value_datum.dptr);
				value_datum.dptr = NULL;
				value_datum.dsize = 0;
			} else {
				value_datum.dsize = (size_t) read;
			}
		} else {
			value_datum.dptr = NULL;
			value_datum.dsize = 0;
		}
	}
	return value_datum;
}
/* }}} */

/* {{{ flatfile_delete
 * Returns 1 if deleted, 0 if not found, -1 on read error. */
int flatfile_delete(flatfile *dba, datum key_datum) {
	char *key = key_datum.dptr;
	size_t size = key_datum.dsize;
	size_t buf_size = FLATFILE_BLOCK_SIZE;
	char *buf = emalloc(buf_size);
	size_t num;
	size_t pos;

	php_stream_rewind(dba->fp);
	while(!php_stream_eof(dba->fp)) {
		/* read in the length of the key name */
		int res = flatfile_gets(dba->fp, buf, 15);
		if (res <= 0) {
			efree(buf);
			return res < 0 ? -1 : 0;
		}
		if (FLATFILE_GROW_BUF(num, buf, buf_size)) {
			efree(buf);
			return -1;
		}
		pos = php_stream_tell(dba->fp);

		/* read in the key name */
		ssize_t read = php_stream_read(dba->fp, buf, num);
		if (read < 0) {
			efree(buf);
			return -1;
		}
		num = (size_t) read;

		if (size == num && !memcmp(buf, key, size)) {
			php_stream_seek(dba->fp, pos, SEEK_SET);
			php_stream_putc(dba->fp, 0);
			php_stream_flush(dba->fp);
			php_stream_seek(dba->fp, 0L, SEEK_END);
			efree(buf);
			return 1;
		}

		/* read in the length of the value */
		res = flatfile_gets(dba->fp, buf, 15);
		if (res <= 0) {
			efree(buf);
			return res < 0 ? -1 : 0;
		}
		if (FLATFILE_GROW_BUF(num, buf, buf_size)) {
			efree(buf);
			return -1;
		}
		/* read in the value */
		if (php_stream_read(dba->fp, buf, num) < 0) {
			efree(buf);
			return -1;
		}
	}
	efree(buf);
	return 0;
}
/* }}} */

/* {{{ flatfile_findkey
 * Returns 1 if found, 0 if not found, -1 on read error. */
int flatfile_findkey(flatfile *dba, datum key_datum) {
	size_t buf_size = FLATFILE_BLOCK_SIZE;
	char *buf = emalloc(buf_size);
	size_t num;
	int ret=0;
	void *key = key_datum.dptr;
	size_t size = key_datum.dsize;

	php_stream_rewind(dba->fp);
	while (!php_stream_eof(dba->fp)) {
		int res = flatfile_gets(dba->fp, buf, 15);
		if (res <= 0) {
			if (res < 0) {
				ret = -1;
			}
			break;
		}
		if (FLATFILE_GROW_BUF(num, buf, buf_size)) {
			ret = -1;
			break;
		}
		ssize_t read = php_stream_read(dba->fp, buf, num);
		if (read < 0) {
			ret = -1;
			break;
		}
		num = (size_t) read;

		if (size == num) {
			if (!memcmp(buf, key, size)) {
				ret = 1;
				break;
			}
		}
		res = flatfile_gets(dba->fp, buf, 15);
		if (res <= 0) {
			if (res < 0) {
				ret = -1;
			}
			break;
		}
		if (FLATFILE_GROW_BUF(num, buf, buf_size)) {
			ret = -1;
			break;
		}
		if (php_stream_read(dba->fp, buf, num) < 0) {
			ret = -1;
			break;
		}
	}
	efree(buf);
	return ret;
}
/* }}} */

/* {{{ flatfile_firstkey */
datum flatfile_firstkey(flatfile *dba) {
	datum res;
	size_t num;
	size_t buf_size = FLATFILE_BLOCK_SIZE;
	char *buf = emalloc(buf_size);

	php_stream_rewind(dba->fp);
	while(!php_stream_eof(dba->fp)) {
		if (flatfile_gets(dba->fp, buf, 15) != 1) {
			break;
		}
		if (FLATFILE_GROW_BUF(num, buf, buf_size)) {
			break;
		}
		ssize_t read = php_stream_read(dba->fp, buf, num);
		if (read < 0) {
			break;
		}
		num = (size_t) read;

		if (*(buf) != 0) {
			dba->CurrentFlatFilePos = php_stream_tell(dba->fp);
			res.dptr = buf;
			res.dsize = num;
			return res;
		}
		if (flatfile_gets(dba->fp, buf, 15) != 1) {
			break;
		}
		if (FLATFILE_GROW_BUF(num, buf, buf_size)) {
			break;
		}
		if (php_stream_read(dba->fp, buf, num) < 0) {
			break;
		}
	}
	efree(buf);
	dba->CurrentFlatFilePos = 0;
	res.dptr = NULL;
	res.dsize = 0;
	return res;
}
/* }}} */

/* {{{ flatfile_nextkey */
datum flatfile_nextkey(flatfile *dba) {
	datum res;
	size_t num;
	size_t buf_size = FLATFILE_BLOCK_SIZE;
	char *buf = emalloc(buf_size);

	php_stream_seek(dba->fp, dba->CurrentFlatFilePos, SEEK_SET);
	while(!php_stream_eof(dba->fp)) {
		if (flatfile_gets(dba->fp, buf, 15) != 1) {
			break;
		}
		if (FLATFILE_GROW_BUF(num, buf, buf_size)) {
			break;
		}
		if (php_stream_read(dba->fp, buf, num) < 0) {
			break;
		}

		if (flatfile_gets(dba->fp, buf, 15) != 1) {
			break;
		}
		if (FLATFILE_GROW_BUF(num, buf, buf_size)) {
			break;
		}
		ssize_t read = php_stream_read(dba->fp, buf, num);
		if (read < 0) {
			break;
		}
		num = (size_t) read;

		if (*(buf)!=0) {
			dba->CurrentFlatFilePos = php_stream_tell(dba->fp);
			res.dptr = buf;
			res.dsize = num;
			return res;
		}
	}
	efree(buf);
	dba->CurrentFlatFilePos = 0;
	res.dptr = NULL;
	res.dsize = 0;
	return res;
}
/* }}} */

/* {{{ flatfile_version */
const char *flatfile_version(void)
{
	return "1.0, $Id$";
}
/* }}} */
