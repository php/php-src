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
 */

/* Fuzzes request variable parsing: the query string ($_GET), cookies
 * ($_COOKIE), urlencoded bodies ($_POST) and multipart bodies ($_POST and
 * $_FILES, main/rfc1867.c).
 *
 * Input: content type, cookie header and query string, each terminated by a
 * NUL byte, followed by the request body. */

#include "fuzzer.h"

#include "main/php.h"
#include "main/php_main.h"
#include "main/SAPI.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "fuzzer-sapi.h"

static const char *body;
static size_t body_len;
static size_t body_pos;
static char *cookie;
/* sapi_activate() only reads the body and cookies when a server context is set. */
static int server_context;

static size_t fuzzer_read_post(char *buffer, size_t count)
{
	size_t remaining = body_len - body_pos;
	size_t n = count < remaining ? count : remaining;
	memcpy(buffer, body + body_pos, n);
	body_pos += n;
	return n;
}

static char *fuzzer_read_cookies(void)
{
	return cookie;
}

int LLVMFuzzerTestOneInput(const uint8_t *Data, size_t Size)
{
	/* The fields are needed before the request starts and until it has shut
	 * down, so they use malloc instead of the request-bound emalloc. */
	const uint8_t *data = Data;
	size_t size = Size;
	char *fields[3] = {NULL, NULL, NULL};

	for (int i = 0; i < 3; i++) {
		const uint8_t *end = memchr(data, '\0', size);
		if (!end) {
			goto out;
		}
		size_t len = end - data;
		fields[i] = malloc(len + 1);
		memcpy(fields[i], data, len);
		fields[i][len] = '\0';
		data += len + 1;
		size -= len + 1;
	}

	body = (const char *) data;
	body_len = size;
	body_pos = 0;
	cookie = fields[1];

	sapi_module.read_post = fuzzer_read_post;
	sapi_module.read_cookies = fuzzer_read_cookies;

	SG(request_info).request_method = "POST";
	SG(request_info).content_type = fields[0];
	SG(request_info).query_string = fields[2];
	SG(request_info).content_length = (zend_long) body_len;
	SG(server_context) = &server_context;

	if (fuzzer_request_startup() == FAILURE) {
		goto out;
	}

	fuzzer_request_shutdown();

out:
	SG(server_context) = NULL;
	SG(request_info).content_type = NULL;
	SG(request_info).query_string = NULL;
	cookie = NULL;
	for (int i = 0; i < 3; i++) {
		free(fields[i]);
	}
	return 0;
}

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
	/* Build every superglobal at request startup, including $_FILES. */
	fuzzer_init_php(
		"auto_globals_jit=0\n"
		"variables_order=EGPCS\n"
		"file_uploads=1\n"
		"max_file_uploads=20\n"
		"max_input_vars=1000\n"
		"max_input_nesting_level=64\n");

	return 0;
}
