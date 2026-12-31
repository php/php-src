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
  | Authors: Wez Furlong <wez@thebrainroom.com>                          |
  |          Daniel Lowrey <rdlowrey@php.net>                            |
  |          Chris Wright <daverandom@php.net>                           |
  |          Jakub Zelenka <bukka@php.net>                               |
  |          Vincent Jardin <vjardin@free.fr>                            |
  +----------------------------------------------------------------------+
*/

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "php.h"
#include "ext/uri/php_uri.h"
#include "streams/php_streams_int.h"
#include "zend_smart_str.h"
#include "zend_exceptions.h"
#include "php_openssl.h"
#include "php_openssl_backend.h"
#include "php_io.h"
#include <openssl/ssl.h>
#include <openssl/rsa.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>
#include <openssl/err.h>
#include <openssl/bn.h>
#include <openssl/dh.h>

#ifdef PHP_WIN32
#include "win32/winutil.h"
#include "win32/time.h"
#include <Ws2tcpip.h>
#include <Wincrypt.h>
/* These are from Wincrypt.h, they conflict with OpenSSL */
#undef X509_NAME
#undef X509_CERT_PAIR
#undef X509_EXTENSIONS
#endif

#ifndef MSG_DONTWAIT
# define MSG_DONTWAIT 0
#endif

#ifdef HAVE_ARPA_INET_H
#include <arpa/inet.h>
#endif

/* Flags for determining allowed stream crypto methods */
#define STREAM_CRYPTO_IS_CLIENT            (1<<0)
#define STREAM_CRYPTO_METHOD_SSLv2         (1<<1)
#define STREAM_CRYPTO_METHOD_SSLv3         (1<<2)
#define STREAM_CRYPTO_METHOD_TLSv1_0       (1<<3)
#define STREAM_CRYPTO_METHOD_TLSv1_1       (1<<4)
#define STREAM_CRYPTO_METHOD_TLSv1_2       (1<<5)
#define STREAM_CRYPTO_METHOD_TLSv1_3       (1<<6)

#ifndef OPENSSL_NO_TLS1_METHOD
#define HAVE_TLS1 1
#endif

#ifndef OPENSSL_NO_TLS1_1_METHOD
#define HAVE_TLS11 1
#endif

#ifndef OPENSSL_NO_TLS1_2_METHOD
#define HAVE_TLS12 1
#endif

#ifndef OPENSSL_NO_TLS1_3
#define HAVE_TLS13 1
#endif

#ifndef OPENSSL_NO_ECDH
#define HAVE_ECDH 1
#endif

#ifndef OPENSSL_NO_TLSEXT
#define HAVE_TLS_SNI 1
#define HAVE_TLS_ALPN 1
#endif

#ifndef LIBRESSL_VERSION_NUMBER
#define HAVE_SEC_LEVEL 1
#endif

#if OPENSSL_VERSION_NUMBER < 0x40000000L && !defined(OPENSSL_NO_SSL3)
#define HAVE_SSL3 1
#define PHP_OPENSSL_MIN_PROTO_VERSION STREAM_CRYPTO_METHOD_SSLv3
#else
#define PHP_OPENSSL_MIN_PROTO_VERSION STREAM_CRYPTO_METHOD_TLSv1_0
#endif
#ifdef HAVE_TLS13
#define PHP_OPENSSL_MAX_PROTO_VERSION STREAM_CRYPTO_METHOD_TLSv1_3
#else
#define PHP_OPENSSL_MAX_PROTO_VERSION STREAM_CRYPTO_METHOD_TLSv1_2
#endif

/* Simplify ssl context option retrieval */
#define GET_VER_OPT(_name) \
	(PHP_STREAM_CONTEXT(stream) && (val = php_stream_context_get_option(PHP_STREAM_CONTEXT(stream), "ssl", _name)) != NULL)
#define GET_VER_OPT_STRING(_name, _str) \
	do { \
		if (GET_VER_OPT(_name)) { \
			if (try_convert_to_string(val)) _str = Z_STRVAL_P(val); \
		} \
	} while (0)
#define GET_VER_OPT_STRINGL(_name, _str, _len) \
	do { \
		if (GET_VER_OPT(_name)) { \
			if (try_convert_to_string(val)) { \
				_str = Z_STRVAL_P(val); \
				_len = Z_STRLEN_P(val); \
			} \
		} \
	} while (0)
#define GET_VER_OPT_LONG(_name, _num) \
	if (GET_VER_OPT(_name)) _num = zval_get_long(val)

#ifdef HAVE_IPV6
/* Used for IPv6 Address peer verification */
#define EXPAND_IPV6_ADDRESS(_str, _bytes) \
	do { \
		snprintf(_str, 40, "%X:%X:%X:%X:%X:%X:%X:%X", \
			_bytes[0] << 8 | _bytes[1], \
			_bytes[2] << 8 | _bytes[3], \
			_bytes[4] << 8 | _bytes[5], \
			_bytes[6] << 8 | _bytes[7], \
			_bytes[8] << 8 | _bytes[9], \
			_bytes[10] << 8 | _bytes[11], \
			_bytes[12] << 8 | _bytes[13], \
			_bytes[14] << 8 | _bytes[15] \
		); \
	} while(0)
#define HAVE_IPV6_SAN 1
#endif

extern php_stream* php_openssl_get_stream_from_ssl_handle(const SSL *ssl);
extern zend_string* php_openssl_x509_fingerprint(
		X509 *peer, const char *method, bool raw, php_stream *stream);
extern int php_openssl_get_ssl_stream_data_index(void);
static struct timeval php_openssl_subtract_timeval(struct timeval a, struct timeval b);
static int php_openssl_compare_timeval(struct timeval a, struct timeval b);
static ssize_t php_openssl_sockop_io(int read, php_stream *stream, char *buf, size_t count);

static const php_stream_ops php_openssl_socket_ops;

/* Certificate contexts used for server-side SNI selection */
typedef struct _php_openssl_sni_cert_t {
	char *name;
	SSL_CTX *ctx;
} php_openssl_sni_cert_t;

/* Provides leaky bucket handhsake renegotiation rate-limiting  */
typedef struct _php_openssl_handshake_bucket_t {
	zend_long prev_handshake;
	zend_long limit;
	zend_long window;
	float tokens;
	unsigned should_close;
} php_openssl_handshake_bucket_t;

#ifdef HAVE_TLS_ALPN
/* Holds the available server ALPN protocols for negotiation */
typedef struct _php_openssl_alpn_ctx_t {
	unsigned char *data;
	unsigned short len;
} php_openssl_alpn_ctx;
#endif

/* TLS 1.3 PSK ciphersuite IDs */
static const unsigned char php_openssl_tls13_aes128gcmsha256_id[] = { 0x13, 0x01 };
static const unsigned char php_openssl_tls13_aes256gcmsha384_id[] = { 0x13, 0x02 };

/* Holds PSK callbacks */
typedef struct _php_openssl_psk_callbacks_t {
	int refcount;
	zend_fcall_info_cache client_cb;
	zend_fcall_info_cache server_cb;
} php_openssl_psk_callbacks_t;

#ifdef HAVE_TLS13
/* TLS 1.3 early data (0-RTT) handshake phase */
typedef enum {
	PHP_OPENSSL_EARLY_DATA_NONE = 0,
	PHP_OPENSSL_EARLY_DATA_ACTIVE,
	PHP_OPENSSL_EARLY_DATA_DONE,
} php_openssl_early_data_state_t;

/* Size of the buffer used to drain server-side early data chunk by chunk */
#define PHP_OPENSSL_EARLY_DATA_CHUNK 16384

/* Holds the server early data callback */
typedef struct _php_openssl_early_data_callbacks_t {
	int refcount;
	zend_fcall_info_cache read_cb;
} php_openssl_early_data_callbacks_t;
#endif

/* Holds session callback */
typedef struct _php_openssl_session_callbacks_t {
	int refcount;
	zend_fcall_info_cache new_cb;
	zend_fcall_info_cache get_cb;
	zend_fcall_info_cache remove_cb;
} php_openssl_session_callbacks_t;

/* This implementation is very closely tied to the that of the native
 * sockets implemented in the core.
 * Don't try this technique in other extensions!
 * */
typedef struct _php_openssl_netstream_data_t {
	php_netstream_data_t s;
	SSL *ssl_handle;
	SSL_CTX *ctx;
	struct timeval connect_timeout;
	int enable_on_connect;
	int is_client;
	int ssl_active;
	int last_status;
	php_stream_xport_crypt_method_t method;
	php_openssl_handshake_bucket_t *reneg;
	php_openssl_sni_cert_t *sni_certs;
	unsigned sni_cert_count;
#ifdef HAVE_TLS_ALPN
	php_openssl_alpn_ctx alpn_ctx;
#endif
	php_openssl_session_callbacks_t *session_callbacks;
	php_openssl_psk_callbacks_t *psk_callbacks;
	/* Identity buffer for TLS 1.3 client PSK whose lifetime outlives the
	 * psk_use_session_cb call but OpenSSL doesn't free it, so we own it. */
	unsigned char *psk_identity_buf;
	size_t psk_identity_len;
#ifdef HAVE_TLS13
	/* TLS 1.3 early data (0-RTT) */
	php_openssl_early_data_callbacks_t *early_data_callbacks;
	/* Client payload to send as early data, borrowed for the handshake */
	zend_string *early_data_send;
	size_t early_data_offset;
	php_openssl_early_data_state_t early_data_state;
#endif
	char *url_name;
	unsigned state_set:1;
	unsigned _spare:31;
} php_openssl_netstream_data_t;

/* it doesn't matter that we do some hash traversal here, since it is done only
 * in an error condition arising from a network connection problem */
static int php_openssl_is_http_stream_talking_to_iis(php_stream *stream) /* {{{ */
{
	if (Z_TYPE(stream->wrapperdata) == IS_ARRAY &&
		stream->wrapper &&
		strcasecmp(stream->wrapper->wops->label, "HTTP") == 0
	) {
		/* the wrapperdata is an array zval containing the headers */
		zval *tmp;

#define SERVER_MICROSOFT_IIS	"Server: Microsoft-IIS"
#define SERVER_GOOGLE "Server: GFE/"

		ZEND_HASH_FOREACH_VAL(Z_ARRVAL(stream->wrapperdata), tmp) {
			if (zend_string_equals_literal_ci(Z_STR_P(tmp), SERVER_MICROSOFT_IIS)) {
				return 1;
			} else if (zend_string_equals_literal_ci(Z_STR_P(tmp), SERVER_GOOGLE)) {
				return 1;
			}
		} ZEND_HASH_FOREACH_END();
	}
	return 0;
}
/* }}} */

static int php_openssl_handle_ssl_error(php_stream *stream, int nr_bytes, bool is_init) /* {{{ */
{
	php_openssl_netstream_data_t *sslsock = (php_openssl_netstream_data_t*)stream->abstract;
	int err = SSL_get_error(sslsock->ssl_handle, nr_bytes);
	char esbuf[512];
	smart_str ebuf = {0};
	unsigned long ecode;
	bool retry = true;

	switch(err) {
		case SSL_ERROR_ZERO_RETURN:
			/* SSL terminated (but socket may still be active) */
			retry = false;
			break;
		case SSL_ERROR_WANT_READ:
		case SSL_ERROR_WANT_WRITE:
			/* re-negotiation, or perhaps the SSL layer needs more
			 * packets: retry in next iteration */
			errno = EAGAIN;
			retry = is_init ? true : sslsock->s.is_blocked;
			if (!retry) {
				sslsock->last_status = err == SSL_ERROR_WANT_READ ?
						STREAM_CRYPTO_STATUS_WANT_READ : STREAM_CRYPTO_STATUS_WANT_WRITE;
			}
			break;
		case SSL_ERROR_SYSCALL:
			if (ERR_peek_error() == 0) {
				if (nr_bytes == 0) {
					if (!php_openssl_is_http_stream_talking_to_iis(stream) && ERR_get_error() != 0) {
						php_stream_warn(stream, ProtocolError, "SSL: fatal protocol error");
					}
					SSL_set_shutdown(sslsock->ssl_handle, SSL_SENT_SHUTDOWN|SSL_RECEIVED_SHUTDOWN);
					stream->eof = 1;
					retry = false;
				} else {
					char *estr = php_socket_strerror(php_socket_errno(), NULL, 0);
					php_stream_warn(stream, ProtocolError, "SSL: %s", estr);

					efree(estr);
					retry = false;
				}
				break;
			}

			ZEND_FALLTHROUGH;
		default:
			/* some other error */
			ecode = ERR_get_error();

			switch (ERR_GET_REASON(ecode)) {
				case SSL_R_NO_SHARED_CIPHER:
					php_stream_warn(stream, ProtocolError,
							"SSL_R_NO_SHARED_CIPHER: no suitable shared cipher could be used.  "
							"This could be because the server is missing an SSL certificate "
							"(local_cert context option)");
					retry = false;
					break;

				default:
					do {
						/* NULL is automatically added */
						ERR_error_string_n(ecode, esbuf, sizeof(esbuf));
						if (ebuf.s) {
							smart_str_appendc(&ebuf, '\n');
						}
						smart_str_appends(&ebuf, esbuf);
					} while ((ecode = ERR_get_error()) != 0);

					zend_string *openssl_error = smart_str_extract(&ebuf);
					if (ZSTR_LEN(openssl_error) == 0) {
						php_stream_warn(stream, ProtocolError,
								"SSL operation failed with code %d.",
								err);
					} else {
						php_stream_warn(stream, ProtocolError,
								"SSL operation failed with code %d. OpenSSL Error messages:\n%pS",
								err, openssl_error);
					}
					zend_string_release_ex(openssl_error, false);
			}

			retry = false;
			errno = 0;
	}
	return retry;
}
/* }}} */

static int verify_callback(int preverify_ok, X509_STORE_CTX *ctx) /* {{{ */
{
	php_stream *stream;
	SSL *ssl;
	int err, depth, ret;
	zval *val;
	zend_ulong allowed_depth = OPENSSL_DEFAULT_STREAM_VERIFY_DEPTH;


	ret = preverify_ok;

	/* determine the status for the current cert */
	err = X509_STORE_CTX_get_error(ctx);
	depth = X509_STORE_CTX_get_error_depth(ctx);

	/* conjure the stream & context to use */
	ssl = X509_STORE_CTX_get_ex_data(ctx, SSL_get_ex_data_X509_STORE_CTX_idx());
	stream = (php_stream*)SSL_get_ex_data(ssl, php_openssl_get_ssl_stream_data_index());

	/* if allow_self_signed is set, make sure that verification succeeds */
	if (err == X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT &&
		GET_VER_OPT("allow_self_signed") &&
		zend_is_true(val)
	) {
		ret = 1;
	}

	/* check the depth */
	GET_VER_OPT_LONG("verify_depth", allowed_depth);
	if ((zend_ulong)depth > allowed_depth) {
		ret = 0;
		X509_STORE_CTX_set_error(ctx, X509_V_ERR_CERT_CHAIN_TOO_LONG);
	}

	return ret;
}
/* }}} */

static bool php_openssl_x509_fingerprint_is_equal(php_stream *stream, X509 *peer, const char *method, const zend_string *expected)
{
	bool is_equal = false;
	zend_string *fingerprint = php_openssl_x509_fingerprint(peer, method, false, stream);
	if (fingerprint) {
		is_equal = zend_string_equals_ci(fingerprint, expected);
		zend_string_release_ex(fingerprint, false);
	}

	return is_equal;
}

static bool php_openssl_x509_fingerprint_match(php_stream *stream, X509 *peer, const zval *val)
{
	if (Z_TYPE_P(val) == IS_STRING) {
		const char *method = NULL;

		switch (Z_STRLEN_P(val)) {
			case 32:
				method = "md5";
				break;

			case 40:
				method = "sha1";
				break;
		}

		if (UNEXPECTED(method == NULL)) {
			php_stream_warn(stream, AuthFailed, "peer_fingerprint length doesn't match a md5 or sha1 hash");
			return false;
		}
		if (!php_openssl_x509_fingerprint_is_equal(stream, peer, method, Z_STR_P(val))) {
			php_stream_warn(stream, AuthFailed, "peer_fingerprint match failure");
			return false;
		}
		return true;
	} else if (Z_TYPE_P(val) == IS_ARRAY) {
		zval *current;
		zend_string *key;

		if (!zend_hash_num_elements(Z_ARRVAL_P(val))) {
			// TODO: Should this be a ValueError (also must not be empty error)?
			php_stream_warn(stream, Generic, "Invalid peer_fingerprint array; [algo => fingerprint] form required");
			return false;
		}

		ZEND_HASH_FOREACH_STR_KEY_VAL(Z_ARRVAL_P(val), key, current) {
			if (key == NULL || Z_TYPE_P(current) != IS_STRING) {
				// TODO: Should this be a ValueError?
				php_stream_warn(stream, Generic, "Invalid peer_fingerprint array; [algo => fingerprint] form required");
				return false;
			}
			if (!php_openssl_x509_fingerprint_is_equal(stream, peer, ZSTR_VAL(key), Z_STR_P(current))) {
				php_stream_warn(stream, AuthFailed, "peer_fingerprint match failure");
				return false;
			}
		} ZEND_HASH_FOREACH_END();

		return true;
	} else {
		// TODO: Should this be a TypeError?
		php_stream_warn(stream, Generic,
			"Invalid peer_fingerprint value; fingerprint string or array of the form [algo => fingerprint] required");
	}

	return false;
}

static bool php_openssl_matches_wildcard_name(const char *subjectname, const char *certname) /* {{{ */
{
	const char *wildcard = NULL;
	size_t prefix_len, suffix_len, subject_len;

	if (strcasecmp(subjectname, certname) == 0) {
		return true;
	}

	/* wildcard, if present, must only be present in the left-most component */
	if (!(wildcard = strchr(certname, '*')) || memchr(certname, '.', wildcard - certname)) {
		return false;
	}

	/* 1) prefix, if not empty, must match subject */
	prefix_len = wildcard - certname;
	if (prefix_len && strncasecmp(subjectname, certname, prefix_len) != 0) {
		return false;
	}

	suffix_len = strlen(wildcard + 1);
	subject_len = strlen(subjectname);
	if (suffix_len + prefix_len <= subject_len) {
		/* 2) suffix must match
		 * 3) no . between prefix and suffix
		 **/
		return strcasecmp(wildcard + 1, subjectname + subject_len - suffix_len) == 0 &&
			memchr(subjectname + prefix_len, '.', subject_len - suffix_len - prefix_len) == NULL;
	}

	return false;
}
/* }}} */

static bool php_openssl_matches_san_list(
		X509 *peer, const char *subject_name, bool *has_service_id)
{
	int i, len;
	unsigned char *cert_name = NULL;
	char ipbuffer[64];

	GENERAL_NAMES *alt_names = X509_get_ext_d2i(peer, NID_subject_alt_name, 0, 0);
	int alt_name_count = sk_GENERAL_NAME_num(alt_names);

	*has_service_id = false;

#ifdef HAVE_IPV6_SAN
	/* detect if subject name is an IPv6 address and expand once if required */
	char subject_name_ipv6_expanded[40];
	unsigned char ipv6[16];
	bool subject_name_is_ipv6 = false;
	subject_name_ipv6_expanded[0] = 0;

	if (inet_pton(AF_INET6, subject_name, &ipv6)) {
		EXPAND_IPV6_ADDRESS(subject_name_ipv6_expanded, ipv6);
		subject_name_is_ipv6 = true;
	}
#endif

	for (i = 0; i < alt_name_count; i++) {
		GENERAL_NAME *san = sk_GENERAL_NAME_value(alt_names, i);

		if (san->type == GEN_DNS) {
			*has_service_id = true;

			if (ASN1_STRING_to_UTF8(&cert_name, san->d.dNSName) < 0) {
				/* TODO: warn ? */
				continue;
			}
			if (ASN1_STRING_get_length(san->d.dNSName) != strlen((const char*)cert_name)) {
				OPENSSL_free(cert_name);
				/* prevent null-byte poisoning*/
				continue;
			}

			/* accommodate valid FQDN entries ending in "." */
			len = strlen((const char*)cert_name);
			if (len && strcmp((const char *)&cert_name[len-1], ".") == 0) {
				cert_name[len-1] = '\0';
			}

			if (php_openssl_matches_wildcard_name(subject_name, (const char *)cert_name)) {
				OPENSSL_free(cert_name);
				sk_GENERAL_NAME_pop_free(alt_names, GENERAL_NAME_free);

				return true;
			}
			OPENSSL_free(cert_name);
		} else if (san->type == GEN_IPADD) {
			if (ASN1_STRING_get_length(san->d.iPAddress) == 4) {
				snprintf(ipbuffer, sizeof(ipbuffer), "%d.%d.%d.%d",
					ASN1_STRING_get0_data(san->d.iPAddress)[0],
					ASN1_STRING_get0_data(san->d.iPAddress)[1],
					ASN1_STRING_get0_data(san->d.iPAddress)[2],
					ASN1_STRING_get0_data(san->d.iPAddress)[3]
				);
				if (strcasecmp(subject_name, (const char*)ipbuffer) == 0) {
					sk_GENERAL_NAME_pop_free(alt_names, GENERAL_NAME_free);

					return true;
				}
			}
#ifdef HAVE_IPV6_SAN
			else if (ASN1_STRING_get_length(san->d.ip) == 16 && subject_name_is_ipv6) {
				ipbuffer[0] = 0;
				EXPAND_IPV6_ADDRESS(ipbuffer, ASN1_STRING_get0_data(san->d.iPAddress));
				if (strcasecmp((const char*)subject_name_ipv6_expanded, (const char*)ipbuffer) == 0) {
					sk_GENERAL_NAME_pop_free(alt_names, GENERAL_NAME_free);

					return true;
				}
			}
#endif
		} else if (san->type == GEN_URI) {
			*has_service_id = true;
		} else if (san->type == GEN_OTHERNAME) {
			char oid[32];

			/* SRV-ID, matched by OID because NID_SRVName needs OpenSSL 3.0 */
			if (OBJ_obj2txt(oid, sizeof(oid), san->d.otherName->type_id, 1) > 0
					&& strcmp(oid, "1.3.6.1.5.5.7.8.7") == 0) {
				*has_service_id = true;
			}
		}
	}

	sk_GENERAL_NAME_pop_free(alt_names, GENERAL_NAME_free);

	return false;
}

static bool php_openssl_matches_common_name(php_stream *stream, const X509 *peer, const char *subject_name) /* {{{ */
{
	unsigned char *cert_name = NULL;
#if PHP_OPENSSL_API_VERSION < 0x30000
	X509_NAME *name;
#else
	const X509_NAME *name;
#endif
	const X509_NAME_ENTRY *name_entry;
	const ASN1_STRING *name_asn1;
	bool is_match = false;
	int name_index;
	int cert_name_len;

	name = X509_get_subject_name(peer);
	name_index = X509_NAME_get_index_by_NID(name, NID_commonName, -1);
	if (name_index == -1) {
		php_stream_warn(stream, NetworkRecvFailed, "Unable to locate peer certificate CN");
		return false;
	}

	name_entry = X509_NAME_get_entry(name, name_index);
	if (name_entry == NULL) {
		php_stream_warn(stream, NetworkRecvFailed, "Unable to locate peer certificate CN");
		return false;
	}
	name_asn1 = X509_NAME_ENTRY_get_data(name_entry);
	cert_name_len = ASN1_STRING_get_length(name_asn1);
	cert_name = (unsigned char *) estrndup((const char *) ASN1_STRING_get0_data(name_asn1), cert_name_len);

	if ((size_t)cert_name_len != strlen((const char *)cert_name)) {
		php_stream_warn(stream, AuthFailed, "Peer certificate CN=`%.*s' is malformed", cert_name_len, (const char *)cert_name);
	} else if (php_openssl_matches_wildcard_name(subject_name, (const char *)cert_name)) {
		is_match = true;
	} else {
		php_stream_warn(stream, AuthFailed,
			"Peer certificate CN=`%.*s' did not match expected CN=`%s'",
			cert_name_len, (const char *)cert_name, subject_name);
	}

	efree(cert_name);

	return is_match;
}
/* }}} */

static zend_result php_openssl_apply_peer_verification_policy(SSL *ssl, X509 *peer, php_stream *stream) /* {{{ */
{
	zval *val = NULL;
	zval *peer_fingerprint;
	char *peer_name = NULL;
	int err,
		must_verify_peer,
		must_verify_peer_name,
		must_verify_fingerprint;

	php_openssl_netstream_data_t *sslsock = (php_openssl_netstream_data_t*)stream->abstract;

	must_verify_peer = GET_VER_OPT("verify_peer")
		? zend_is_true(val)
		: sslsock->is_client;

	must_verify_peer_name = GET_VER_OPT("verify_peer_name")
		? zend_is_true(val)
		: sslsock->is_client;

	must_verify_fingerprint = GET_VER_OPT("peer_fingerprint");
	peer_fingerprint = val;

	if ((must_verify_peer || must_verify_peer_name || must_verify_fingerprint) && peer == NULL) {
		php_stream_warn(stream, NetworkRecvFailed, "Could not get peer certificate");
		return FAILURE;
	}

	/* Verify the peer against using CA file/path settings */
	if (must_verify_peer) {
		err = SSL_get_verify_result(ssl);
		switch (err) {
			case X509_V_OK:
				/* fine */
				break;
			case X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT:
				if (GET_VER_OPT("allow_self_signed") && zend_is_true(val)) {
					/* allowed */
					break;
				}
				/* not allowed, so fall through */
				ZEND_FALLTHROUGH;
			default:
				php_stream_warn(stream, AuthFailed, "Could not verify peer: code:%d %s",
						err,
						X509_verify_cert_error_string(err)
				);
				return FAILURE;
		}
	}

	/* If a peer_fingerprint match is required this trumps peer and peer_name verification */
	if (must_verify_fingerprint) {
		if (Z_TYPE_P(peer_fingerprint) == IS_STRING || Z_TYPE_P(peer_fingerprint) == IS_ARRAY) {
			if (!php_openssl_x509_fingerprint_match(stream, peer, peer_fingerprint)) {
				return FAILURE;
			}
		} else {
			php_stream_warn(stream, AuthFailed,
				"Expected peer fingerprint must be a string or an array"
			);
			return FAILURE;
		}
	}

	/* verify the host name presented in the peer certificate */
	if (must_verify_peer_name) {
		GET_VER_OPT_STRING("peer_name", peer_name);

		/* If no peer name was specified we use the autodetected url name in client environments */
		if (peer_name == NULL && sslsock->is_client) {
			peer_name = sslsock->url_name;
		}

		if (peer_name) {
			bool has_service_id = false;

			if (php_openssl_matches_san_list(peer, peer_name, &has_service_id)) {
				return SUCCESS;
			} else if (has_service_id) {
				/* CN must be ignored if the certificate presents a service identity. */
				php_stream_warn(stream, AuthFailed,
					"Peer certificate subjectAltName did not match expected name `%s'",
					peer_name);
				return FAILURE;
			} else if (php_openssl_matches_common_name(stream, peer, peer_name)) {
				return SUCCESS;
			} else {
				return FAILURE;
			}
		} else {
			return FAILURE;
		}
	}

	return SUCCESS;
}
/* }}} */

static int php_openssl_passwd_callback(char *buf, int num, int verify, void *data) /* {{{ */
{
	php_stream *stream = (php_stream *)data;
	zval *val = NULL;
	char *passphrase = NULL;
	/* TODO: could expand this to make a callback into PHP user-space */

	GET_VER_OPT_STRING("passphrase", passphrase);

	if (passphrase) {
		if (Z_STRLEN_P(val) < (size_t)num - 1) {
			memcpy(buf, Z_STRVAL_P(val), Z_STRLEN_P(val)+1);
			return (int)Z_STRLEN_P(val);
		}
	}
	return 0;
}
/* }}} */

#ifdef PHP_WIN32
#define RETURN_CERT_VERIFY_FAILURE(code) X509_STORE_CTX_set_error(x509_store_ctx, code); return 0;
static int php_openssl_win_cert_verify_callback(X509_STORE_CTX *x509_store_ctx, void *arg) /* {{{ */
{
	PCCERT_CONTEXT cert_ctx = NULL;
	PCCERT_CHAIN_CONTEXT cert_chain_ctx = NULL;
	X509 *cert = X509_STORE_CTX_get0_cert(x509_store_ctx);

	php_stream *stream;
	php_openssl_netstream_data_t *sslsock;
	zval *val;
	bool is_self_signed = false;


	SSL *ssl = X509_STORE_CTX_get_ex_data(x509_store_ctx, SSL_get_ex_data_X509_STORE_CTX_idx());
	stream = (php_stream*)SSL_get_ex_data(ssl, php_openssl_get_ssl_stream_data_index());
	sslsock = (php_openssl_netstream_data_t*)stream->abstract;

	{ /* First convert the x509 struct back to a DER encoded buffer and let Windows decode it into a form it can work with */
		unsigned char *der_buf = NULL;
		int der_len;

		der_len = i2d_X509(cert, &der_buf);
		if (der_len < 0) {
			unsigned long err_code, e;
			char err_buf[512];

			while ((e = ERR_get_error()) != 0) {
				err_code = e;
			}

			php_stream_warn(stream, EncodingFailed,
				"Error encoding X509 certificate: %lu: %s", err_code, ERR_error_string(err_code, err_buf));
			RETURN_CERT_VERIFY_FAILURE(SSL_R_CERTIFICATE_VERIFY_FAILED);
		}

		cert_ctx = CertCreateCertificateContext(X509_ASN_ENCODING, der_buf, der_len);
		OPENSSL_free(der_buf);

		if (cert_ctx == NULL) {
			char *err = php_win_err();
			php_stream_warn(stream, CreateFailed, "Error creating certificate context: %s", err);
			php_win_err_free(err);
			RETURN_CERT_VERIFY_FAILURE(SSL_R_CERTIFICATE_VERIFY_FAILED);
		}
	}

	{ /* Next fetch the relevant cert chain from the store */
		CERT_ENHKEY_USAGE enhkey_usage = {0};
		CERT_USAGE_MATCH cert_usage = {0};
		CERT_CHAIN_PARA chain_params = {sizeof(CERT_CHAIN_PARA)};
		LPSTR usages[] = {szOID_PKIX_KP_SERVER_AUTH, szOID_SERVER_GATED_CRYPTO, szOID_SGC_NETSCAPE};
		DWORD chain_flags = 0;
		unsigned long allowed_depth = OPENSSL_DEFAULT_STREAM_VERIFY_DEPTH;
		unsigned int i;

		enhkey_usage.cUsageIdentifier = 3;
		enhkey_usage.rgpszUsageIdentifier = usages;
		cert_usage.dwType = USAGE_MATCH_TYPE_OR;
		cert_usage.Usage = enhkey_usage;
		chain_params.RequestedUsage = cert_usage;
		chain_flags = CERT_CHAIN_CACHE_END_CERT | CERT_CHAIN_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT;

		if (!CertGetCertificateChain(NULL, cert_ctx, NULL, NULL, &chain_params, chain_flags, NULL, &cert_chain_ctx)) {
			char *err = php_win_err();
			php_stream_warn(stream, NetworkRecvFailed, "Error getting certificate chain: %s", err);
			php_win_err_free(err);
			CertFreeCertificateContext(cert_ctx);
			RETURN_CERT_VERIFY_FAILURE(SSL_R_CERTIFICATE_VERIFY_FAILED);
		}

		/* check if the cert is self-signed */
		if (cert_chain_ctx->cChain > 0 && cert_chain_ctx->rgpChain[0]->cElement > 0
			&& (cert_chain_ctx->rgpChain[0]->rgpElement[0]->TrustStatus.dwInfoStatus & CERT_TRUST_IS_SELF_SIGNED) != 0) {
			is_self_signed = true;
		}

		/* check the depth */
		GET_VER_OPT_LONG("verify_depth", allowed_depth);

		for (i = 0; i < cert_chain_ctx->cChain; i++) {
			if (cert_chain_ctx->rgpChain[i]->cElement > allowed_depth) {
				CertFreeCertificateChain(cert_chain_ctx);
				CertFreeCertificateContext(cert_ctx);
				RETURN_CERT_VERIFY_FAILURE(X509_V_ERR_CERT_CHAIN_TOO_LONG);
			}
		}
	}

	{ /* Then verify it against a policy */
		SSL_EXTRA_CERT_CHAIN_POLICY_PARA ssl_policy_params = {{sizeof(SSL_EXTRA_CERT_CHAIN_POLICY_PARA)}};
		CERT_CHAIN_POLICY_PARA chain_policy_params = {sizeof(CERT_CHAIN_POLICY_PARA)};
		CERT_CHAIN_POLICY_STATUS chain_policy_status = {sizeof(CERT_CHAIN_POLICY_STATUS)};
		BOOL verify_result;

		ssl_policy_params.dwAuthType = (sslsock->is_client) ? AUTHTYPE_SERVER : AUTHTYPE_CLIENT;
		/* we validate the name ourselves using the peer_name
		   ctx option, so no need to use a server name here */
		ssl_policy_params.pwszServerName = NULL;
		chain_policy_params.pvExtraPolicyPara = &ssl_policy_params;

		verify_result = CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, cert_chain_ctx, &chain_policy_params, &chain_policy_status);

		CertFreeCertificateChain(cert_chain_ctx);
		CertFreeCertificateContext(cert_ctx);

		if (!verify_result) {
			char *err = php_win_err();
			php_stream_warn(stream, AuthFailed, "Error verifying certificate chain policy: %s", err);
			php_win_err_free(err);
			RETURN_CERT_VERIFY_FAILURE(SSL_R_CERTIFICATE_VERIFY_FAILED);
		}

		if (chain_policy_status.dwError != 0) {
			/* The chain does not match the policy */
			if (is_self_signed && chain_policy_status.dwError == CERT_E_UNTRUSTEDROOT
				&& GET_VER_OPT("allow_self_signed") && zend_is_true(val)) {
				/* allow self-signed certs */
				X509_STORE_CTX_set_error(x509_store_ctx, X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT);
			} else {
				RETURN_CERT_VERIFY_FAILURE(SSL_R_CERTIFICATE_VERIFY_FAILED);
			}
		}
	}

	return 1;
}
/* }}} */
#endif

static long php_openssl_load_stream_cafile(X509_STORE *cert_store, const char *cafile) /* {{{ */
{
	php_stream *stream;
	X509 *cert;
	BIO *buffer;
	int buffer_active = 0;
	char *line = NULL;
	size_t line_len;
	long certs_added = 0;

	stream = php_stream_open_wrapper(cafile, "rb", 0, NULL);

	if (stream == NULL) {
		// TODO: no stream and no wrapper, cannot use php_stream_warn(stream, ReadFailed, ...) nor php_stream_wrapper_log_error()
		php_error(E_WARNING, "failed loading cafile stream: `%s'", cafile);
		return 0;
	} else if (stream->wrapper->is_url) {
		php_stream_warn(stream, PermissionDenied, "remote cafile streams are disabled for security purposes");
		php_stream_close(stream);
		return 0;
	}

	cert_start: {
		line = php_stream_get_line(stream, NULL, 0, &line_len);
		if (line == NULL) {
			goto stream_complete;
		} else if (!strcmp(line, "-----BEGIN CERTIFICATE-----\n") ||
			!strcmp(line, "-----BEGIN CERTIFICATE-----\r\n")
		) {
			buffer = BIO_new(BIO_s_mem());
			buffer_active = 1;
			goto cert_line;
		} else {
			efree(line);
			goto cert_start;
		}
	}

	cert_line: {
		BIO_puts(buffer, line);
		efree(line);
		line = php_stream_get_line(stream, NULL, 0, &line_len);
		if (line == NULL) {
			goto stream_complete;
		} else if (!strcmp(line, "-----END CERTIFICATE-----") ||
			!strcmp(line, "-----END CERTIFICATE-----\n") ||
			!strcmp(line, "-----END CERTIFICATE-----\r\n")
		) {
			goto add_cert;
		} else {
			goto cert_line;
		}
	}

	add_cert: {
		BIO_puts(buffer, line);
		efree(line);
		cert = php_openssl_pem_read_bio_x509(buffer);
		BIO_free(buffer);
		buffer_active = 0;
		if (cert && X509_STORE_add_cert(cert_store, cert)) {
			++certs_added;
		}
		/* TODO: notify user when adding certificate failed? */
		X509_free(cert);
		goto cert_start;
	}

stream_complete:
	if (certs_added == 0) {
		php_stream_warn(stream, DecodingFailed, "no valid certs found cafile stream: '%s'", cafile);
	}

	php_stream_close(stream);
	if (buffer_active == 1) {
		BIO_free(buffer);
	}

	return certs_added;
}
/* }}} */

static zend_result php_openssl_enable_peer_verification(SSL_CTX *ctx, php_stream *stream) /* {{{ */
{
	zval *val = NULL;
	const char *cafile = NULL;
	const char *capath = NULL;
	php_openssl_netstream_data_t *sslsock = (php_openssl_netstream_data_t*)stream->abstract;

	GET_VER_OPT_STRING("cafile", cafile);
	GET_VER_OPT_STRING("capath", capath);

	if (cafile == NULL) {
		const zend_string *cafile_str = zend_ini_str_literal("openssl.cafile");
		cafile = ZSTR_LEN(cafile_str) ? ZSTR_VAL(cafile_str) : NULL;
	} else if (!sslsock->is_client) {
		/* Servers need to load and assign CA names from the cafile */
		STACK_OF(X509_NAME) *cert_names = SSL_load_client_CA_file(cafile);
		if (cert_names != NULL) {
			SSL_CTX_set_client_CA_list(ctx, cert_names);
		} else {
			php_stream_warn(stream, InvalidFormat, "SSL: failed loading CA names from cafile");
			return FAILURE;
		}
	}

	if (capath == NULL) {
		const zend_string *capath_str = zend_ini_str_literal("openssl.capath");
		capath = ZSTR_LEN(capath_str) ? ZSTR_VAL(capath_str) : NULL;
	}

	if (cafile || capath) {
		if (!SSL_CTX_load_verify_locations(ctx, cafile, capath)) {
			ERR_clear_error();
			if (cafile && !php_openssl_load_stream_cafile(SSL_CTX_get_cert_store(ctx), cafile)) {
				return FAILURE;
			}
		}
	} else {
#ifdef PHP_WIN32
		SSL_CTX_set_cert_verify_callback(ctx, php_openssl_win_cert_verify_callback, NULL);
#else
		if (sslsock->is_client && !SSL_CTX_set_default_verify_paths(ctx)) {
			php_stream_warn(stream, ProtocolError,
				"Unable to set default verify locations and no CA settings specified");
			return FAILURE;
		}
#endif
	}

	SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, verify_callback);

	return SUCCESS;
}
/* }}} */

static void php_openssl_disable_peer_verification(SSL_CTX *ctx, php_stream *stream) /* {{{ */
{
	SSL_CTX_set_verify(ctx, SSL_VERIFY_NONE, NULL);
}
/* }}} */

static zend_result php_openssl_set_pkcs11_cert(SSL_CTX *ctx, php_stream *stream, zend_string *uri)
{
	zval *val;
	zend_string *pin = GET_VER_OPT("passphrase") ? zval_try_get_string(val) : ZSTR_EMPTY_ALLOC();

	if (pin == NULL) {
		return FAILURE;
	}

	X509 *cert = php_openssl_pkcs11_load_x509(
			ZSTR_VAL(uri), ZSTR_LEN(uri), ZSTR_VAL(pin), ZSTR_LEN(pin), 0, stream);
	zend_string_release(pin);
	if (cert == NULL || SSL_CTX_use_certificate(ctx, cert) != 1) {
		php_stream_warn(stream, WriteFailed, "Unable to set local cert from PKCS#11 URI");
		X509_free(cert);
		return FAILURE;
	}
	X509_free(cert);

	return SUCCESS;
}

static zend_result php_openssl_set_pkcs11_private_key(
		SSL_CTX *ctx, php_stream *stream, zend_string *uri)
{
	zval *val;
	zend_string *pin = GET_VER_OPT("passphrase") ? zval_try_get_string(val) : ZSTR_EMPTY_ALLOC();

	if (pin == NULL) {
		return FAILURE;
	}

	EVP_PKEY *pkey = php_openssl_pkcs11_load_pkey(
			ZSTR_VAL(uri), ZSTR_LEN(uri), false, ZSTR_VAL(pin), ZSTR_LEN(pin), 0, stream);
	zend_string_release(pin);
	if (pkey == NULL || SSL_CTX_use_PrivateKey(ctx, pkey) != 1) {
		php_stream_warn(stream, WriteFailed, "Unable to set private key from PKCS#11 URI");
		EVP_PKEY_free(pkey);
		return FAILURE;
	}
	EVP_PKEY_free(pkey);

	return SUCCESS;
}

static bool php_openssl_is_pem(const zend_string *str)
{
	return zend_memnstr(ZSTR_VAL(str), "-----BEGIN ", sizeof("-----BEGIN ") - 1,
			ZSTR_VAL(str) + ZSTR_LEN(str)) != NULL;
}

static zend_result php_openssl_set_pem_cert(SSL_CTX *ctx, php_stream *stream, zend_string *pem)
{
	pem_password_cb *password_cb = SSL_CTX_get_default_passwd_cb(ctx);
	void *password_data = SSL_CTX_get_default_passwd_cb_userdata(ctx);
	BIO *in = BIO_new_mem_buf(ZSTR_VAL(pem), (int) ZSTR_LEN(pem));
	X509 *cert = in != NULL ? PEM_read_bio_X509_AUX(in, NULL, password_cb, password_data) : NULL;
	bool success = cert != NULL && SSL_CTX_use_certificate(ctx, cert) == 1;
	X509_free(cert);

	while (success && (cert = PEM_read_bio_X509(in, NULL, password_cb, password_data)) != NULL) {
		if (SSL_CTX_add0_chain_cert(ctx, cert) != 1) {
			X509_free(cert);
			success = false;
		}
	}
	BIO_free(in);

	/* the end of the string is the only valid reason to stop */
	unsigned long error = ERR_peek_last_error();
	if (!success || ERR_GET_LIB(error) != ERR_LIB_PEM
			|| ERR_GET_REASON(error) != PEM_R_NO_START_LINE) {
		php_stream_warn(stream, WriteFailed, "Unable to set local cert from PEM string");
		return FAILURE;
	}
	ERR_clear_error();

	return SUCCESS;
}

static zend_result php_openssl_set_pem_private_key(
		SSL_CTX *ctx, php_stream *stream, zend_string *pem)
{
	pem_password_cb *password_cb = SSL_CTX_get_default_passwd_cb(ctx);
	void *password_data = SSL_CTX_get_default_passwd_cb_userdata(ctx);
	BIO *in = BIO_new_mem_buf(ZSTR_VAL(pem), (int) ZSTR_LEN(pem));
	EVP_PKEY *pkey = in != NULL ? PEM_read_bio_PrivateKey(in, NULL, password_cb, password_data) : NULL;
	BIO_free(in);

	if (pkey == NULL || SSL_CTX_use_PrivateKey(ctx, pkey) != 1) {
		php_stream_warn(stream, WriteFailed, "Unable to set private key from PEM string");
		EVP_PKEY_free(pkey);
		return FAILURE;
	}
	EVP_PKEY_free(pkey);

	return SUCCESS;
}

static zend_result php_openssl_set_certificate(
		SSL_CTX *ctx, php_stream *stream, zend_string *certfile)
{
	char resolved_path_buff[MAXPATHLEN];

	if (php_openssl_is_pkcs11_uri(ZSTR_VAL(certfile), ZSTR_LEN(certfile))) {
		return php_openssl_set_pkcs11_cert(ctx, stream, certfile);
	}
	if (php_openssl_is_pem(certfile)) {
		return php_openssl_set_pem_cert(ctx, stream, certfile);
	}

	if (!php_openssl_check_path_str_ex(
			certfile, resolved_path_buff, 0,
			zend_string_starts_with_literal(certfile, "file://"), false,
			"local_cert in ssl stream context", stream)) {
		php_stream_warn(stream, NotFound, "Unable to get real path of certificate file `%s'", ZSTR_VAL(certfile));
		return FAILURE;
	}
	/* a certificate to use for authentication */
	if (SSL_CTX_use_certificate_chain_file(ctx, resolved_path_buff) != 1) {
		php_stream_warn(stream, WriteFailed,
			"Unable to set local cert chain file `%s'; Check that your cafile/capath "
			"settings include details of your certificate and its issuer",
			ZSTR_VAL(certfile));
		return FAILURE;
	}

	return SUCCESS;
}

static zend_result php_openssl_set_private_key(
		SSL_CTX *ctx, php_stream *stream, zend_string *private_key)
{
	char resolved_path_buff[MAXPATHLEN];

	if (php_openssl_is_pkcs11_uri(ZSTR_VAL(private_key), ZSTR_LEN(private_key))) {
		return php_openssl_set_pkcs11_private_key(ctx, stream, private_key);
	}
	if (php_openssl_is_pem(private_key)) {
		return php_openssl_set_pem_private_key(ctx, stream, private_key);
	}

	if (!php_openssl_check_path_str_ex(
			private_key, resolved_path_buff, 0,
			zend_string_starts_with_literal(private_key, "file://"), false,
			"local_pk in ssl stream context", stream)) {
		php_stream_warn(stream, NotFound, "Unable to get real path of private key file `%s'", ZSTR_VAL(private_key));
		return FAILURE;
	}
	if (SSL_CTX_use_PrivateKey_file(ctx, resolved_path_buff, SSL_FILETYPE_PEM) != 1) {
		php_stream_warn(stream, WriteFailed, "Unable to set private key file `%s'", resolved_path_buff);
		return FAILURE;
	}

	return SUCCESS;
}

static zend_result php_openssl_set_certificate_object(SSL_CTX *ctx, php_stream *stream, zval *val)
{
	if (SSL_CTX_use_certificate(ctx, Z_OPENSSL_CERTIFICATE_P(val)->x509) != 1) {
		php_stream_warn(stream, WriteFailed, "Unable to set local cert from OpenSSLCertificate object");
		return FAILURE;
	}

	return SUCCESS;
}

static zend_result php_openssl_set_private_key_object(SSL_CTX *ctx, php_stream *stream, zval *val)
{
	php_openssl_pkey_object *key = Z_OPENSSL_PKEY_P(val);

	/* SSL_CTX_use_PrivateKey() accepts a public key */
	if (!key->is_private || SSL_CTX_use_PrivateKey(ctx, key->pkey) != 1) {
		php_stream_warn(stream, WriteFailed, "Unable to set private key from OpenSSLAsymmetricKey object");
		return FAILURE;
	}

	return SUCCESS;
}

static zend_result php_openssl_set_local_pk(SSL_CTX *ctx, php_stream *stream, zend_string *certfile)
{
	zval *val;

	if (!GET_VER_OPT("local_pk")) {
		if (certfile == NULL) {
			php_stream_warn(stream, NotFound, "local_pk must be set if local_cert is an OpenSSLCertificate object");
			return FAILURE;
		}
		/* by default, the private key is in the same place as the certificate */
		return php_openssl_set_private_key(ctx, stream, certfile);
	}

	ZVAL_DEREF(val);
	if (php_openssl_is_pkey_ce(val)) {
		return php_openssl_set_private_key_object(ctx, stream, val);
	}

	zend_string *private_key = zval_try_get_string(val);
	if (private_key == NULL) {
		return FAILURE;
	}
	zend_result result = php_openssl_set_private_key(ctx, stream, private_key);
	zend_string_release(private_key);

	return result;
}

static zend_result php_openssl_set_local_cert(SSL_CTX *ctx, php_stream *stream) /* {{{ */
{
	zval *val;
	zend_string *certfile = NULL;
	zend_result result;

	if (!GET_VER_OPT("local_cert")) {
		return SUCCESS;
	}

	ZVAL_DEREF(val);
	if (php_openssl_is_certificate_ce(val)) {
		result = php_openssl_set_certificate_object(ctx, stream, val);
	} else {
		/* getting another option can call __toString(), which can change this one */
		certfile = zval_try_get_string(val);
		if (certfile == NULL) {
			return FAILURE;
		}
		result = php_openssl_set_certificate(ctx, stream, certfile);
	}

	if (result == SUCCESS) {
		result = php_openssl_set_local_pk(ctx, stream, certfile);
	}
	if (certfile != NULL) {
		zend_string_release(certfile);
	}

	if (result == SUCCESS && !SSL_CTX_check_private_key(ctx)) {
		php_stream_warn(stream, PermissionDenied, "Private key does not match certificate!");
	}

	return result;
}
/* }}} */

static inline int php_openssl_get_min_proto_version_flag(int flags) /* {{{ */
{
	int ver;
	/* TLS 1.3 can be asked for on a build that does not have it */
	for (ver = PHP_OPENSSL_MIN_PROTO_VERSION; ver <= STREAM_CRYPTO_METHOD_TLSv1_3; ver <<= 1) {
		if (flags & ver) {
			return ver;
		}
	}
	return PHP_OPENSSL_MAX_PROTO_VERSION;
}
/* }}} */

static inline int php_openssl_get_max_proto_version_flag(int flags) /* {{{ */
{
	int ver;
	for (ver = PHP_OPENSSL_MAX_PROTO_VERSION; ver >= PHP_OPENSSL_MIN_PROTO_VERSION; ver >>= 1) {
		if (flags & ver) {
			return ver;
		}
	}
	return STREAM_CRYPTO_METHOD_TLSv1_3;
}
/* }}} */

static inline int php_openssl_map_proto_version(int flag) /* {{{ */
{
	switch (flag) {
#ifdef HAVE_TLS13
		case STREAM_CRYPTO_METHOD_TLSv1_3:
			return TLS1_3_VERSION;
#endif
		case STREAM_CRYPTO_METHOD_TLSv1_2:
			return TLS1_2_VERSION;
		case STREAM_CRYPTO_METHOD_TLSv1_1:
			return TLS1_1_VERSION;
		case STREAM_CRYPTO_METHOD_TLSv1_0:
			return TLS1_VERSION;
#ifdef HAVE_SSL3
		case STREAM_CRYPTO_METHOD_SSLv3:
			return SSL3_VERSION;
#endif
		default:
			return TLS1_2_VERSION;
	}
}
/* }}} */

static int php_openssl_get_min_proto_version(int flags) /* {{{ */
{
	return php_openssl_map_proto_version(php_openssl_get_min_proto_version_flag(flags));
}
/* }}} */

static int php_openssl_get_max_proto_version(int flags) /* {{{ */
{
	return php_openssl_map_proto_version(php_openssl_get_max_proto_version_flag(flags));
}
/* }}} */

static int php_openssl_get_proto_version_flags(int flags, int min, int max) /* {{{ */
{
	int ver;

	if (!min) {
		min = php_openssl_get_min_proto_version_flag(flags);
	}
	if (!max) {
		max = php_openssl_get_max_proto_version_flag(flags);
	}

	for (ver = PHP_OPENSSL_MIN_PROTO_VERSION; ver <= PHP_OPENSSL_MAX_PROTO_VERSION; ver <<= 1) {
		if (ver >= min && ver <= max) {
			if (!(flags & ver)) {
				flags |= ver;
			}
		} else if (flags & ver) {
			flags &= ~ver;
		}
	}

	return flags;
}
/* }}} */

#ifndef HAVE_TLS13
static bool php_openssl_is_tls13_required(int flags, int min)
{
	if (!min) {
		min = php_openssl_get_min_proto_version_flag(flags);
	}

	return min > PHP_OPENSSL_MAX_PROTO_VERSION;
}
#endif

static void php_openssl_limit_handshake_reneg(const SSL *ssl) /* {{{ */
{
	php_stream *stream;
	php_openssl_netstream_data_t *sslsock;
	struct timeval now;
	zend_long elapsed_time;

	stream = php_openssl_get_stream_from_ssl_handle(ssl);
	sslsock = (php_openssl_netstream_data_t*)stream->abstract;
	gettimeofday(&now, NULL);

	/* The initial handshake is never rate-limited */
	if (sslsock->reneg->prev_handshake == 0) {
		sslsock->reneg->prev_handshake = now.tv_sec;
		return;
	}

	elapsed_time = (now.tv_sec - sslsock->reneg->prev_handshake);
	sslsock->reneg->prev_handshake = now.tv_sec;
	sslsock->reneg->tokens -= (elapsed_time * (sslsock->reneg->limit / sslsock->reneg->window));

	if (sslsock->reneg->tokens < 0) {
		sslsock->reneg->tokens = 0;
	}
	++sslsock->reneg->tokens;

	/* The token level exceeds our allowed limit */
	if (sslsock->reneg->tokens > sslsock->reneg->limit) {
		zval *val;
		sslsock->reneg->should_close = 1;

		if (PHP_STREAM_CONTEXT(stream) && (val = php_stream_context_get_option(PHP_STREAM_CONTEXT(stream),
				"ssl", "reneg_limit_callback")) != NULL
		) {
			zend_fcall_info_cache fcc;

			if (!zend_is_callable(val, &fcc, NULL)) {
				php_stream_warn(stream, UserspaceCallFailed, "SSL: failed invoking reneg limit notification callback");
				return;
			}
			zval param, retval;

			php_stream_to_zval(stream, &param);

			/* Closing the stream inside this callback would segfault! */
			stream->flags |= PHP_STREAM_FLAG_NO_FCLOSE;
			zend_call_known_fcc(&fcc, &retval, 1, &param, NULL);
			stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
			/* Release potential trampoline */
			zend_release_fcall_info_cache(&fcc);

			/* If the reneg_limit_callback returned true don't auto-close */
			if (Z_TYPE(retval) == IS_TRUE) {
				sslsock->reneg->should_close = 0;
			}

			zval_ptr_dtor(&retval);
		} else {
			php_stream_warn(stream, ProtocolError,
				"SSL: client-initiated handshake rate limit exceeded by peer");
		}
	}
}
/* }}} */

static void php_openssl_info_callback(const SSL *ssl, int where, int ret) /* {{{ */
{
	/* Rate-limit client-initiated handshake renegotiation to prevent DoS */
	if (where & SSL_CB_HANDSHAKE_START) {
		php_openssl_limit_handshake_reneg(ssl);
	}
}
/* }}} */

static void php_openssl_init_server_reneg_limit(php_stream *stream, php_openssl_netstream_data_t *sslsock) /* {{{ */
{
	zval *val;
	zend_long limit = OPENSSL_DEFAULT_RENEG_LIMIT;
	zend_long window = OPENSSL_DEFAULT_RENEG_WINDOW;

	if (PHP_STREAM_CONTEXT(stream) &&
		NULL != (val = php_stream_context_get_option(PHP_STREAM_CONTEXT(stream), "ssl", "reneg_limit"))
	) {
		limit = zval_get_long(val);
	}

	/* No renegotiation rate-limiting */
	if (limit < 0) {
		return;
	}

	if (PHP_STREAM_CONTEXT(stream) &&
		NULL != (val = php_stream_context_get_option(PHP_STREAM_CONTEXT(stream), "ssl", "reneg_window"))
	) {
		window = zval_get_long(val);
	}

	sslsock->reneg = (void*)pemalloc(sizeof(php_openssl_handshake_bucket_t),
		php_stream_is_persistent(stream)
	);

	sslsock->reneg->limit = limit;
	sslsock->reneg->window = window;
	sslsock->reneg->prev_handshake = 0;
	sslsock->reneg->tokens = 0;
	sslsock->reneg->should_close = 0;

	SSL_set_info_callback(sslsock->ssl_handle, php_openssl_info_callback);
}
/* }}} */

static zend_result php_openssl_set_server_dh_param(php_stream * stream, SSL_CTX *ctx) /* {{{ */
{
	zval *zdhpath = php_stream_context_get_option(PHP_STREAM_CONTEXT(stream), "ssl", "dh_param");
	if (zdhpath == NULL) {
#if 0
	/* Coming in OpenSSL 1.1 ... eventually we'll want to enable this
	 * in the absence of an explicit dh_param.
	 */
	SSL_CTX_set_dh_auto(ctx, 1);
#endif
		return SUCCESS;
	}

	if (!try_convert_to_string(zdhpath)) {
		return FAILURE;
	}

	BIO *bio = BIO_new_file(Z_STRVAL_P(zdhpath), PHP_OPENSSL_BIO_MODE_R(PKCS7_BINARY));

	if (bio == NULL) {
		php_stream_warn(stream, NotFound, "Invalid dh_param");
		return FAILURE;
	}

#if PHP_OPENSSL_API_VERSION >= 0x30000
	EVP_PKEY *pkey = PEM_read_bio_Parameters(bio, NULL);
	BIO_free(bio);

	if (pkey == NULL) {
		php_stream_warn(stream, ReadFailed, "Failed reading DH params");
		return FAILURE;
	}

	if (SSL_CTX_set0_tmp_dh_pkey(ctx, pkey) == 0) {
		php_stream_warn(stream, WriteFailed, "Failed assigning DH params");
		EVP_PKEY_free(pkey);
		return FAILURE;
	}
#else
	DH *dh = PEM_read_bio_DHparams(bio, NULL, NULL, NULL);
	BIO_free(bio);

	if (dh == NULL) {
		php_stream_warn(stream, ReadFailed, "Failed reading DH params");
		return FAILURE;
	}

	if (SSL_CTX_set_tmp_dh(ctx, dh) == 0) {
		php_stream_warn(stream, WriteFailed, "Failed assigning DH params");
		DH_free(dh);
		return FAILURE;
	}

	DH_free(dh);
#endif

	return SUCCESS;
}
/* }}} */

static zend_result php_openssl_set_server_specific_opts(php_stream *stream, SSL_CTX *ctx) /* {{{ */
{
	zval *zv;
	long ssl_ctx_options = SSL_CTX_get_options(ctx);

	/* We now use php_openssl_tmp_rsa_cb to generate a key of appropriate size whenever necessary */
	if (php_stream_context_get_option(PHP_STREAM_CONTEXT(stream), "ssl", "rsa_key_size") != NULL) {
		// TODO: Should this be E_DEPRECATED instead?
		php_stream_warn(stream, Generic, "rsa_key_size context option has been removed");
	}

	if (php_openssl_set_server_dh_param(stream, ctx) == FAILURE) {
		return FAILURE;
	}

	zv = php_stream_context_get_option(PHP_STREAM_CONTEXT(stream), "ssl", "single_dh_use");
	if (zv == NULL || zend_is_true(zv)) {
		ssl_ctx_options |= SSL_OP_SINGLE_DH_USE;
	}

	zv = php_stream_context_get_option(PHP_STREAM_CONTEXT(stream), "ssl", "honor_cipher_order");
	if (zv == NULL || zend_is_true(zv)) {
		ssl_ctx_options |= SSL_OP_CIPHER_SERVER_PREFERENCE;
	}

	SSL_CTX_set_options(ctx, ssl_ctx_options);

	return SUCCESS;
}
/* }}} */

static zend_result php_openssl_set_cipher_list(php_stream *stream, SSL_CTX *ctx)
{
	zval *val;
	char *cipherlist = NULL;

	GET_VER_OPT_STRING("ciphers", cipherlist);
#ifndef USE_OPENSSL_SYSTEM_CIPHERS
	if (!cipherlist) {
		cipherlist = OPENSSL_DEFAULT_STREAM_CIPHERS;
	}
#endif
	if (cipherlist && SSL_CTX_set_cipher_list(ctx, cipherlist) != 1) {
		return FAILURE;
	}

	return SUCCESS;
}

#ifdef HAVE_TLS_ALPN
static int php_openssl_server_alpn_callback(SSL *ssl_handle,
		const unsigned char **out, unsigned char *outlen,
		const unsigned char *in, unsigned int inlen, void *arg);
#endif

#ifdef HAVE_TLS_SNI
static int php_openssl_server_sni_callback(SSL *ssl_handle, int *al, void *arg) /* {{{ */
{
	php_stream *stream;
	php_openssl_netstream_data_t *sslsock;
	unsigned i;
	const char *server_name;

	server_name = SSL_get_servername(ssl_handle, TLSEXT_NAMETYPE_host_name);

	if (!server_name) {
		return SSL_TLSEXT_ERR_NOACK;
	}

	stream = (php_stream*)SSL_get_ex_data(ssl_handle, php_openssl_get_ssl_stream_data_index());
	sslsock = (php_openssl_netstream_data_t*)stream->abstract;

	if (!(sslsock->sni_cert_count && sslsock->sni_certs)) {
		return SSL_TLSEXT_ERR_NOACK;
	}

	for (i=0; i < sslsock->sni_cert_count; i++) {
		if (php_openssl_matches_wildcard_name(server_name, sslsock->sni_certs[i].name)) {
			SSL_set_SSL_CTX(ssl_handle, sslsock->sni_certs[i].ctx);
			return SSL_TLSEXT_ERR_OK;
		}
	}

	return SSL_TLSEXT_ERR_NOACK;
}
/* }}} */

/* Per-host SNI contexts replace the base one, so apply the base policy to them. */
static zend_result php_openssl_apply_server_policy_to_sni_ctx(php_stream *stream,
		php_openssl_netstream_data_t *sslsock, SSL_CTX *ctx)
{
	if (FAILURE == php_openssl_set_cipher_list(stream, ctx)) {
		return FAILURE;
	}

#ifdef HAVE_SEC_LEVEL
	SSL_CTX_set_security_level(ctx, SSL_CTX_get_security_level(sslsock->ctx));
#endif

	if (FAILURE == php_openssl_set_server_dh_param(stream, ctx)) {
		return FAILURE;
	}

#ifdef HAVE_TLS_ALPN
	if (sslsock->alpn_ctx.data) {
		SSL_CTX_set_alpn_select_cb(ctx, php_openssl_server_alpn_callback, sslsock);
	}
#endif

	return SUCCESS;
}

static SSL_CTX *php_openssl_create_sni_server_ctx(php_stream *stream,
		php_openssl_netstream_data_t *sslsock, char *cert_path, char *key_path)
{
	/* The hello method is not inherited by SSL structs when assigning a new context
	 * inside the SNI callback, so the just use SSLv23 */
	SSL_CTX *ctx = SSL_CTX_new(SSLv23_server_method());
	if (!ctx) {
		php_stream_warn(stream, CreateFailed, "Failed to create the SSL context");
		return NULL;
	}

	/* Must be done before loading the cert and key, OpenSSL checks them against the
	 * security level. */
	if (FAILURE == php_openssl_apply_server_policy_to_sni_ctx(stream, sslsock, ctx)) {
		SSL_CTX_free(ctx);
		return NULL;
	}

	if (SSL_CTX_use_certificate_chain_file(ctx, cert_path) != 1) {
		php_stream_warn(stream, ReadFailed,
			"Failed setting local cert chain file `%s'; " \
			"check that your cafile/capath settings include " \
			"details of your certificate and its issuer",
			cert_path
		);
		SSL_CTX_free(ctx);
		return NULL;
	}
	if (SSL_CTX_use_PrivateKey_file(ctx, key_path, SSL_FILETYPE_PEM) != 1) {
		php_stream_warn(stream, ReadFailed,
			"Failed setting private key from file `%s'",
			key_path
		);
		SSL_CTX_free(ctx);
		return NULL;
	}

	return ctx;
}

static zend_result php_openssl_enable_server_sni(
		php_stream *stream, php_openssl_netstream_data_t *sslsock, bool verify_peer)
{
	zval *val;
	zval *current;
	zend_string *key;
	zend_ulong key_index;
	int i = 0;
	char resolved_path_buff[MAXPATHLEN];
	SSL_CTX *ctx = NULL;

	/* If the stream ctx disables SNI we're finished here */
	if (GET_VER_OPT("SNI_enabled") && !zend_is_true(val)) {
		return SUCCESS;
	}

	/* If no SNI cert array is specified we're finished here */
	if (!GET_VER_OPT("SNI_server_certs")) {
		return SUCCESS;
	}

	if (Z_TYPE_P(val) != IS_ARRAY) {
		// TODO: should this be a TypeError?
		php_stream_warn(stream, Generic,
			"SNI_server_certs requires an array mapping host names to cert paths"
		);
		return FAILURE;
	}

	sslsock->sni_cert_count = zend_hash_num_elements(Z_ARRVAL_P(val));
	if (sslsock->sni_cert_count == 0) {
		// TODO: should this be a ValueError?
		php_stream_warn(stream, Generic,
			"SNI_server_certs host cert array must not be empty"
		);
		return FAILURE;
	}

	sslsock->sni_certs = (php_openssl_sni_cert_t*)safe_pemalloc(sslsock->sni_cert_count,
		sizeof(php_openssl_sni_cert_t), 0, php_stream_is_persistent(stream)
	);
	memset(sslsock->sni_certs, 0, sslsock->sni_cert_count * sizeof(php_openssl_sni_cert_t));

	ZEND_HASH_FOREACH_KEY_VAL(Z_ARRVAL_P(val), key_index, key, current) {
		(void) key_index;

		if (!key) {
			// TODO: should this be a ValueError?
			php_stream_warn(stream, Generic,
				"SNI_server_certs array requires string host name keys"
			);
			return FAILURE;
		}

		ZVAL_DEREF(current);

		if (Z_TYPE_P(current) == IS_ARRAY) {
			zval *local_pk, *local_cert;
			zend_string *local_pk_str, *local_cert_str;
			char resolved_cert_path_buff[MAXPATHLEN], resolved_pk_path_buff[MAXPATHLEN];

			local_cert = zend_hash_str_find(Z_ARRVAL_P(current), "local_cert", sizeof("local_cert")-1);
			if (local_cert == NULL) {
				// TODO: should this be a ValueError?
				php_stream_warn(stream, Generic,
					"local_cert not present in the array"
				);
				return FAILURE;
			}

			local_cert_str = zval_try_get_string(local_cert);
			if (UNEXPECTED(!local_cert_str)) {
				return FAILURE;
			}
			if (!php_openssl_check_path_str_ex(
					local_cert_str, resolved_cert_path_buff, 0, false, false,
					"SNI_server_certs local_cert in ssl stream context", stream)) {
				php_stream_warn(stream, OpenFailed,
					"Failed setting local cert chain file `%pS'; could not open file",
					local_cert_str
				);
				zend_string_release(local_cert_str);
				return FAILURE;
			}
			zend_string_release(local_cert_str);

			local_pk = zend_hash_str_find(Z_ARRVAL_P(current), "local_pk", sizeof("local_pk")-1);
			if (local_pk == NULL) {
				// TODO: should this be a ValueError?
				php_stream_warn(stream, Generic,
					"local_pk not present in the array"
				);
				return FAILURE;
			}

			local_pk_str = zval_try_get_string(local_pk);
			if (UNEXPECTED(!local_pk_str)) {
				return FAILURE;
			}
			if (!php_openssl_check_path_str_ex(
					local_pk_str, resolved_pk_path_buff, 0, false, false,
					"SNI_server_certs local_pk in ssl stream context", stream)) {
				php_stream_warn(stream, OpenFailed,
					"Failed setting local private key file `%pS';  could not open file",
					local_pk_str
				);
				zend_string_release(local_pk_str);
				return FAILURE;
			}
			zend_string_release(local_pk_str);

			ctx = php_openssl_create_sni_server_ctx(stream, sslsock, resolved_cert_path_buff, resolved_pk_path_buff);
		} else if (Z_TYPE_P(current) == IS_STRING) {
			if (php_openssl_check_path_str_ex(Z_STR_P(current), resolved_path_buff, 0, false, false, "SNI_server_certs in ssl stream context", stream)) {
				ctx = php_openssl_create_sni_server_ctx(stream, sslsock, resolved_path_buff, resolved_path_buff);
			} else {
				php_stream_warn(stream, NotFound,
						"Failed setting local cert chain file `%pS'; file not found",
						Z_STR_P(current)
				);
			}
		} else {
			// TODO: should this be a TypeError?
			php_stream_warn(stream, Generic, "SNI_server_certs options values must be of type array|string");
		}

		if (ctx == NULL) {
			return FAILURE;
		}

		if (!verify_peer) {
			php_openssl_disable_peer_verification(ctx, stream);
		} else if (FAILURE == php_openssl_enable_peer_verification(ctx, stream)) {
			return FAILURE;
		}

		sslsock->sni_certs[i].name = pestrdup(ZSTR_VAL(key), php_stream_is_persistent(stream));
		sslsock->sni_certs[i].ctx = ctx;
		++i;

	} ZEND_HASH_FOREACH_END();

	SSL_CTX_set_tlsext_servername_callback(sslsock->ctx, php_openssl_server_sni_callback);

	return SUCCESS;
}

static void php_openssl_share_server_sni(php_stream *stream, php_openssl_netstream_data_t *sslsock,
		const php_openssl_netstream_data_t *parent_sslsock)
{
	if (sslsock->sni_certs || !parent_sslsock->sni_certs || !parent_sslsock->sni_cert_count) {
		return;
	}

	bool persistent = php_stream_is_persistent(stream);
	unsigned count = 0;

	sslsock->sni_certs = safe_pemalloc(parent_sslsock->sni_cert_count,
		sizeof(php_openssl_sni_cert_t), 0, persistent);

	for (unsigned i = 0; i < parent_sslsock->sni_cert_count; i++) {
		const php_openssl_sni_cert_t *parent_cert = &parent_sslsock->sni_certs[i];
		if (!parent_cert->ctx) {
			continue;
		}
		SSL_CTX_up_ref(parent_cert->ctx);
		sslsock->sni_certs[count].ctx = parent_cert->ctx;
		sslsock->sni_certs[count].name = pestrdup(parent_cert->name, persistent);
		count++;
	}

	sslsock->sni_cert_count = count;
}

static void php_openssl_enable_client_sni(php_stream *stream, php_openssl_netstream_data_t *sslsock) /* {{{ */
{
	zval *val;
	char *sni_server_name;

	/* If SNI is explicitly disabled we're finished here */
	if (GET_VER_OPT("SNI_enabled") && !zend_is_true(val)) {
		return;
	}

	sni_server_name = sslsock->url_name;

	GET_VER_OPT_STRING("peer_name", sni_server_name);

	if (sni_server_name) {
		SSL_set_tlsext_host_name(sslsock->ssl_handle, sni_server_name);
	}
}
/* }}} */
#endif

#ifdef HAVE_TLS_ALPN
/**
 * Parses a comma-separated list of strings into a string suitable for SSL_CTX_set_next_protos_advertised
 *   outlen: (output) set to the length of the resulting buffer on success.
 *   err: (maybe NULL) on failure, an error message line is written to this BIO.
 *   in: a NULL terminated string like "abc,def,ghi"
 *
 *   returns: an emalloced buffer or NULL on failure.
 */
static unsigned char *php_openssl_alpn_protos_parse(unsigned short *outlen, const char *in) /* {{{ */
{
	size_t len;
	unsigned char *out;
	size_t i, start = 0;

	len = strlen(in);
	if (len >= 65535) {
		return NULL;
	}

	out = emalloc(len + 1);

	for (i = 0; i <= len; ++i) {
		if (i == len || in[i] == ',') {
			if (i - start > 255) {
				efree(out);
				return NULL;
			}
			out[start] = i - start;
			start = i + 1;
		} else {
			out[i + 1] = in[i];
		}
	}

	*outlen = len + 1;

	return out;
}
/* }}} */

static int php_openssl_server_alpn_callback(SSL *ssl_handle,
		const unsigned char **out, unsigned char *outlen,
		const unsigned char *in, unsigned int inlen, void *arg) /* {{{ */
{
	php_stream *stream = (php_stream *)SSL_get_ex_data(ssl_handle, php_openssl_get_ssl_stream_data_index());
	php_openssl_netstream_data_t *sslsock = (php_openssl_netstream_data_t *)stream->abstract;

	ZEND_ASSERT(sslsock->alpn_ctx.data != NULL);

	if (SSL_select_next_proto((unsigned char **)out, outlen, sslsock->alpn_ctx.data, sslsock->alpn_ctx.len, in, inlen) != OPENSSL_NPN_NEGOTIATED) {
		return SSL_TLSEXT_ERR_NOACK;
	}

	return SSL_TLSEXT_ERR_OK;
}
/* }}} */

#endif

static int php_openssl_get_ctx_stream_data_index(void)
{
	static int ctx_data_index = -1;
	if (ctx_data_index < 0) {
		ctx_data_index = SSL_CTX_get_ex_new_index(0, NULL, NULL, NULL, NULL);
	}
	return ctx_data_index;
}

/**
 * Build a SSL_SESSION suitable for use as an external PSK in TLS 1.3.
 */
static SSL_SESSION *php_openssl_psk_build_session(SSL *ssl,
		const unsigned char *psk, size_t psk_len, const EVP_MD *md)
{
	const SSL_CIPHER *cipher;

	cipher = SSL_CIPHER_find(ssl, php_openssl_tls13_aes128gcmsha256_id);
	if (cipher == NULL) {
		return NULL;
	}

	if (md != NULL && SSL_CIPHER_get_handshake_digest(cipher) != md) {
		/* Fallback to SHA384 if SHA256 doesn't match */
		cipher = SSL_CIPHER_find(ssl, php_openssl_tls13_aes256gcmsha384_id);
		if (cipher == NULL || SSL_CIPHER_get_handshake_digest(cipher) != md) {
			return NULL;
		}
	}

	SSL_SESSION *sess = SSL_SESSION_new();
	if (sess == NULL) {
		return NULL;
	}

	if (!SSL_SESSION_set1_master_key(sess, psk, psk_len)
			|| !SSL_SESSION_set_cipher(sess, cipher)
			|| !SSL_SESSION_set_protocol_version(sess, TLS1_3_VERSION)) {
		SSL_SESSION_free(sess);
		return NULL;
	}

#ifdef HAVE_TLS13
	/* Allow 0-RTT for PSK sessions (0 on the client, so a no-op there) */
	uint32_t max_early_data = SSL_get_max_early_data(ssl);
	if (max_early_data > 0) {
		SSL_SESSION_set_max_early_data(sess, max_early_data);
	}
#endif

	return sess;
}


/**
 * Invoke a user PHP callback (psk_client_cb or psk_server_cb).
 */
static zend_result php_openssl_call_psk_cb(php_stream *stream, zend_fcall_info_cache *fcc,
		const unsigned char *identity, size_t identity_len,
		zval *result)
{
	zval args[2];
	zval retval;
	int argc;

	ZVAL_RES(&args[0], stream->res);

	if (identity != NULL) {
		ZVAL_STRINGL(&args[1], (const char *)identity, identity_len);
		argc = 2;
	} else {
		argc = 1;
	}

	ZVAL_UNDEF(&retval);

	zend_call_known_fcc(fcc, &retval, argc, args, NULL);

	if (identity != NULL) {
		zval_ptr_dtor(&args[1]);
	}

	if (Z_ISUNDEF(retval)) {
		ZVAL_UNDEF(result);
		return FAILURE;
	}

	if (Z_TYPE(retval) == IS_NULL) {
		ZVAL_NULL(result);
		return SUCCESS;
	}

	if (!php_openssl_is_psk_ce(&retval)) {
		zval_ptr_dtor(&retval);
		zend_type_error("PSK callback must return Openssl\\Psk or null");
		ZVAL_UNDEF(result);
		return FAILURE;
	}

	ZVAL_COPY_VALUE(result, &retval);
	return SUCCESS;
}

#ifndef OPENSSL_NO_PSK
/* TLS 1.2 (and below) PSK callbacks. */

static unsigned int php_openssl_psk_client_cb(SSL *ssl, const char *hint,
		char *identity_out, unsigned int max_identity_len,
		unsigned char *psk_out, unsigned int max_psk_len)
{
	(void)hint; /* identity hint deliberately not exposed as it is useless */

	php_stream *stream = (php_stream *)SSL_get_ex_data(ssl,
			php_openssl_get_ssl_stream_data_index());
	if (stream == NULL) {
		return 0;
	}

	php_openssl_netstream_data_t *sslsock =
			(php_openssl_netstream_data_t *)stream->abstract;
	if (sslsock == NULL || sslsock->psk_callbacks == NULL
			|| !ZEND_FCC_INITIALIZED(sslsock->psk_callbacks->client_cb)) {
		return 0;
	}

	bool originally_no_fclose = stream->flags & PHP_STREAM_FLAG_NO_FCLOSE;
	stream->flags |= PHP_STREAM_FLAG_NO_FCLOSE;
	zval result;
	if (php_openssl_call_psk_cb(stream, &sslsock->psk_callbacks->client_cb,
			NULL, 0, &result) != SUCCESS) {
		if (!originally_no_fclose) {
			stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
		}
		return 0;
	}
	if (!originally_no_fclose) {
		stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
	}

	if (Z_TYPE(result) == IS_NULL) {
		return 0;
	}

	zend_string *psk_str = php_openssl_psk_get_psk(&result);
	zend_string *identity_str = php_openssl_psk_get_identity(&result);

	if (psk_str == NULL) {
		zval_ptr_dtor(&result);
		return 0;
	}

	if (identity_str == NULL) {
		zval_ptr_dtor(&result);
		zend_value_error("Client PSK callback must return Openssl\\Psk with a non-null identity");
		return 0;
	}

	/* Returned lengths are untrusted, so bound them to the buffers. */
	if (ZSTR_LEN(identity_str) >= max_identity_len) {
		zend_value_error("PSK identity must be shorter than %u bytes", max_identity_len);
		zval_ptr_dtor(&result);
		return 0;
	}
	if (ZSTR_LEN(psk_str) > max_psk_len) {
		zend_value_error("PSK key must not exceed %u bytes", max_psk_len);
		zval_ptr_dtor(&result);
		return 0;
	}

	memcpy(identity_out, ZSTR_VAL(identity_str), ZSTR_LEN(identity_str));
	identity_out[ZSTR_LEN(identity_str)] = '\0';
	memcpy(psk_out, ZSTR_VAL(psk_str), ZSTR_LEN(psk_str));

	unsigned int psk_len = (unsigned int)ZSTR_LEN(psk_str);
	zval_ptr_dtor(&result);
	return psk_len;
}

static unsigned int php_openssl_psk_server_cb(SSL *ssl, const char *identity,
		unsigned char *psk_out, unsigned int max_psk_len)
{
	php_stream *stream = (php_stream *)SSL_get_ex_data(ssl,
			php_openssl_get_ssl_stream_data_index());
	if (stream == NULL) {
		return 0;
	}

	php_openssl_netstream_data_t *sslsock =
			(php_openssl_netstream_data_t *)stream->abstract;
	if (sslsock == NULL || sslsock->psk_callbacks == NULL
			|| !ZEND_FCC_INITIALIZED(sslsock->psk_callbacks->server_cb)) {
		return 0;
	}

	if (SSL_version(ssl) >= TLS1_3_VERSION) {
		return 0;
	}

	if (identity == NULL) {
		return 0;
	}

	size_t identity_len = strlen(identity);

	bool originally_no_fclose = stream->flags & PHP_STREAM_FLAG_NO_FCLOSE;
	stream->flags |= PHP_STREAM_FLAG_NO_FCLOSE;
	zval result;
	if (php_openssl_call_psk_cb(stream, &sslsock->psk_callbacks->server_cb,
			(const unsigned char *)identity, identity_len, &result) != SUCCESS) {
		if (!originally_no_fclose) {
			stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
		}
		return 0;
	}
	if (!originally_no_fclose) {
		stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
	}

	if (Z_TYPE(result) == IS_NULL) {
		return 0;
	}

	zend_string *psk_str = php_openssl_psk_get_psk(&result);
	if (psk_str == NULL) {
		zval_ptr_dtor(&result);
		return 0;
	}

	/* Returned length is untrusted, so bound it to the buffer. */
	if (ZSTR_LEN(psk_str) > max_psk_len) {
		zend_value_error("PSK key must not exceed %u bytes", max_psk_len);
		zval_ptr_dtor(&result);
		return 0;
	}

	memcpy(psk_out, ZSTR_VAL(psk_str), ZSTR_LEN(psk_str));
	unsigned int psk_len = (unsigned int)ZSTR_LEN(psk_str);

	zval_ptr_dtor(&result);
	return psk_len;
}
#endif /* OPENSSL_NO_PSK */

/* TLS 1.3 PSK callbacks */

static int php_openssl_psk_use_session_cb(SSL *ssl, const EVP_MD *md,
		const unsigned char **id, size_t *idlen, SSL_SESSION **sess)
{
	*id = NULL;
	*idlen = 0;
	*sess = NULL;

	php_stream *stream = (php_stream *)SSL_get_ex_data(ssl,
			php_openssl_get_ssl_stream_data_index());
	if (stream == NULL) {
		return 1;
	}

	php_openssl_netstream_data_t *sslsock =
			(php_openssl_netstream_data_t *)stream->abstract;
	if (sslsock == NULL || sslsock->psk_callbacks == NULL
			|| !ZEND_FCC_INITIALIZED(sslsock->psk_callbacks->client_cb)) {
		return 1;
	}

	bool originally_no_fclose = stream->flags & PHP_STREAM_FLAG_NO_FCLOSE;
	stream->flags |= PHP_STREAM_FLAG_NO_FCLOSE;
	zval result;
	if (php_openssl_call_psk_cb(stream, &sslsock->psk_callbacks->client_cb,
			NULL, 0, &result) != SUCCESS) {
		if (!originally_no_fclose) {
			stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
		}
		return 0;
	}
	if (!originally_no_fclose) {
		stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
	}

	if (Z_TYPE(result) == IS_NULL) {
		return 1; /* user rejected, continue without PSK */
	}

	zend_string *psk_str = php_openssl_psk_get_psk(&result);
	zend_string *identity_str = php_openssl_psk_get_identity(&result);

	if (psk_str == NULL) {
		zval_ptr_dtor(&result);
		return 0;
	}

	if (identity_str == NULL) {
		zval_ptr_dtor(&result);
		zend_value_error("Client PSK callback must return Openssl\\Psk with a non-null identity");
		return 0;
	}

	SSL_SESSION *session = php_openssl_psk_build_session(ssl,
			(const unsigned char *)ZSTR_VAL(psk_str), ZSTR_LEN(psk_str), md);
	if (session == NULL) {
		zval_ptr_dtor(&result);
		if (md != NULL) {
			/* Could not satisfy the server's chosen digest */
			return 1;
		}
		return 0;
	}

	/* Returned length is untrusted, so bound it to the buffer. */
	if (ZSTR_LEN(identity_str) > PHP_OPENSSL_PSK_MAX_IDENTITY_LEN) {
		zend_value_error("PSK identity must not exceed %d bytes", PHP_OPENSSL_PSK_MAX_IDENTITY_LEN);
		SSL_SESSION_free(session);
		zval_ptr_dtor(&result);
		return 0;
	}

	/* Identity buffer must outlive this callback. */
	if (sslsock->psk_identity_buf == NULL) {
		sslsock->psk_identity_buf = emalloc(PHP_OPENSSL_PSK_MAX_IDENTITY_LEN);
	}
	memcpy(sslsock->psk_identity_buf, ZSTR_VAL(identity_str), ZSTR_LEN(identity_str));
	sslsock->psk_identity_len = ZSTR_LEN(identity_str);

	*id = sslsock->psk_identity_buf;
	*idlen = sslsock->psk_identity_len;
	*sess = session;

	zval_ptr_dtor(&result);
	return 1;
}

static int php_openssl_psk_find_session_cb(SSL *ssl, const unsigned char *identity,
		size_t identity_len, SSL_SESSION **sess)
{
	*sess = NULL;

	php_stream *stream = (php_stream *)SSL_get_ex_data(ssl,
			php_openssl_get_ssl_stream_data_index());
	if (stream == NULL) {
		return 1;
	}

	php_openssl_netstream_data_t *sslsock = (php_openssl_netstream_data_t *)stream->abstract;
	if (sslsock == NULL || sslsock->psk_callbacks == NULL
			|| !ZEND_FCC_INITIALIZED(sslsock->psk_callbacks->server_cb)) {
		return 1;
	}

	bool originally_no_fclose = stream->flags & PHP_STREAM_FLAG_NO_FCLOSE;
	stream->flags |= PHP_STREAM_FLAG_NO_FCLOSE;
	zval result;
	if (php_openssl_call_psk_cb(stream, &sslsock->psk_callbacks->server_cb,
			identity, identity_len, &result) != SUCCESS) {
		if (!originally_no_fclose) {
			stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
		}
		return 0;
	}
	if (!originally_no_fclose) {
		stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
	}

	if (Z_TYPE(result) == IS_NULL) {
		return 1; /* identity unknown - let handshake fall through */
	}

	zend_string *psk_str = php_openssl_psk_get_psk(&result);
	if (psk_str == NULL) {
		zval_ptr_dtor(&result);
		return 0;
	}

	SSL_SESSION *session = php_openssl_psk_build_session(ssl,
			(const unsigned char *)ZSTR_VAL(psk_str), ZSTR_LEN(psk_str), NULL);

	zval_ptr_dtor(&result);

	if (session == NULL) {
		return 0;
	}

	*sess = session;
	return 1;
}

/* PSK setup */

static zend_result php_openssl_validate_and_allocate_psk_callback(
		php_stream *stream,
		php_openssl_netstream_data_t *sslsock, const zval *callable,
		bool is_client, bool is_persistent)
{
	const char *callback_name = is_client ? "psk_client_cb" : "psk_server_cb";
	if (is_persistent) {
		php_stream_warn(stream, PersistentNotSupported,
				"%s is not supported for persistent streams", callback_name);
		return FAILURE;
	}

	char *is_callable_error = NULL;
	zend_fcall_info_cache fcc = {0};
	if (!zend_is_callable(callable, &fcc, &is_callable_error)) {
		zend_type_error("%s must be a valid callback, %s",
				callback_name, is_callable_error);
		efree(is_callable_error);
		return FAILURE;
	}

	if (!sslsock->psk_callbacks) {
		sslsock->psk_callbacks = (php_openssl_psk_callbacks_t *)pecalloc(
				1, sizeof(php_openssl_psk_callbacks_t), is_persistent);
		sslsock->psk_callbacks->refcount = 1;
	}
	zend_fcc_addref(&fcc);
	if (is_client) {
		sslsock->psk_callbacks->client_cb = fcc;
	} else {
		sslsock->psk_callbacks->server_cb = fcc;
	}

	return SUCCESS;
}

static zend_result php_openssl_setup_client_psk(php_stream *stream,
		php_openssl_netstream_data_t *sslsock)
{
	zval *val;

	if (!GET_VER_OPT("psk_client_cb")) {
		return SUCCESS;
	}

	if (FAILURE == php_openssl_validate_and_allocate_psk_callback(
			stream, sslsock, val, true, php_stream_is_persistent(stream))) {
		return FAILURE;
	}

#ifndef OPENSSL_NO_PSK
	SSL_CTX_set_psk_client_callback(sslsock->ctx, php_openssl_psk_client_cb);
#endif
	SSL_CTX_set_psk_use_session_callback(sslsock->ctx, php_openssl_psk_use_session_cb);

	return SUCCESS;
}

static zend_result php_openssl_setup_server_psk(php_stream *stream,
		php_openssl_netstream_data_t *sslsock)
{
	zval *val;

	if (!GET_VER_OPT("psk_server_cb")) {
		return SUCCESS;
	}

	if (FAILURE == php_openssl_validate_and_allocate_psk_callback(
			stream, sslsock, val, false, php_stream_is_persistent(stream))) {
		return FAILURE;
	}

#ifndef OPENSSL_NO_PSK
	SSL_CTX_set_psk_server_callback(sslsock->ctx, php_openssl_psk_server_cb);
#endif
	SSL_CTX_set_psk_find_session_callback(sslsock->ctx, php_openssl_psk_find_session_cb);

	if (!GET_VER_OPT("session_id_context")) {
		static const unsigned char default_psk_sid_ctx[] = "PHP_PSK";
		SSL_CTX_set_session_id_context(sslsock->ctx, default_psk_sid_ctx,
				sizeof(default_psk_sid_ctx) - 1);
	}

	return SUCCESS;
}

#ifdef HAVE_TLS13
/* Stash the client early data (0-RTT) payload to be sent during the handshake. */
static zend_result php_openssl_setup_client_early_data(php_stream *stream,
		php_openssl_netstream_data_t *sslsock)
{
	zval *val;

	if (!GET_VER_OPT("early_data")) {
		return SUCCESS;
	}

	if (Z_TYPE_P(val) != IS_STRING) {
		zend_type_error("early_data must be a string");
		return FAILURE;
	}

	if (Z_STRLEN_P(val) > 0) {
		sslsock->early_data_send = zend_string_dup(Z_STR_P(val), php_stream_is_persistent(stream));
	}

	return SUCCESS;
}

/* Configure server acceptance of early data (0-RTT) and the receive callback. */
static zend_result php_openssl_setup_server_early_data(php_stream *stream,
		php_openssl_netstream_data_t *sslsock)
{
	zval *val;
	zend_long max_early_data = 0;

	if (GET_VER_OPT("max_early_data")) {
		max_early_data = zval_get_long(val);
		if (max_early_data < 0 || (uint64_t) max_early_data > UINT32_MAX) {
			zend_value_error("max_early_data must be between 0 and %u", UINT32_MAX);
			return FAILURE;
		}
	}

	if (GET_VER_OPT("early_data_cb")) {
		if (php_stream_is_persistent(stream)) {
			php_stream_warn(stream, PersistentNotSupported,
					"early_data_cb is not supported for persistent streams");
			return FAILURE;
		}

		char *is_callable_error = NULL;
		zend_fcall_info_cache fcc = {0};
		if (!zend_is_callable(val, &fcc, &is_callable_error)) {
			zend_type_error("early_data_cb must be a valid callback, %s", is_callable_error);
			efree(is_callable_error);
			return FAILURE;
		}

		sslsock->early_data_callbacks = pecalloc(1, sizeof(php_openssl_early_data_callbacks_t), 0);
		sslsock->early_data_callbacks->refcount = 1;
		zend_fcc_addref(&fcc);
		sslsock->early_data_callbacks->read_cb = fcc;

		/* A callback without an explicit limit still enables 0-RTT */
		if (max_early_data == 0) {
			max_early_data = PHP_OPENSSL_EARLY_DATA_CHUNK;
		}
	}

	if (max_early_data > 0) {
		SSL_CTX_set_max_early_data(sslsock->ctx, (uint32_t) max_early_data);
		/* Accept as much as we advertise (recv limit defaults to 16 KB otherwise) */
		SSL_CTX_set_recv_max_early_data(sslsock->ctx, (uint32_t) max_early_data);
		/* 0-RTT requires resumption, so ensure the server cache is not left off */
		if (SSL_CTX_get_session_cache_mode(sslsock->ctx) == SSL_SESS_CACHE_OFF) {
			SSL_CTX_set_session_cache_mode(sslsock->ctx, SSL_SESS_CACHE_SERVER);
		}
	}

	return SUCCESS;
}

/* Whether the server context enables early data (0-RTT). */
static bool php_openssl_is_server_early_data_enabled(php_stream *stream)
{
	zval *val;

	if (GET_VER_OPT("early_data_cb")) {
		return true;
	}

	return GET_VER_OPT("max_early_data") && zval_get_long(val) > 0;
}
#endif

/**
 * OpenSSL new session callback - called when a new session is established
 */
static int php_openssl_session_new_cb(SSL *ssl, SSL_SESSION *session)
{
	php_stream *stream = (php_stream *)SSL_get_ex_data(ssl, php_openssl_get_ssl_stream_data_index());
	if (!stream) {
		return 0;
	}

	php_openssl_netstream_data_t *sslsock = (php_openssl_netstream_data_t *)stream->abstract;
	if (!sslsock || !sslsock->session_callbacks) {
		return 0;
	}

	/* Increment reference - we're giving ownership to the PHP object */
	SSL_SESSION_up_ref(session);

	zval args[2];

	ZVAL_RES(&args[0], stream->res);
	php_openssl_session_object_init(&args[1], session);

	bool originally_no_fclose = stream->flags & PHP_STREAM_FLAG_NO_FCLOSE;
	stream->flags |= PHP_STREAM_FLAG_NO_FCLOSE;
	zend_call_known_fcc(&sslsock->session_callbacks->new_cb, NULL, 2, args, NULL);
	if (!originally_no_fclose) {
		stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
	}

	zval_ptr_dtor(&args[1]);

	return 0;
}

/**
 * OpenSSL get session callback - called when server needs to retrieve a session
 */
static SSL_SESSION *php_openssl_session_get_cb(SSL *ssl, const unsigned char *session_id,
		int session_id_len, int *copy)
{
	php_stream *stream = (php_stream *)SSL_get_ex_data(ssl, php_openssl_get_ssl_stream_data_index());
	if (!stream) {
		*copy = 0;
		return NULL;
	}

	php_openssl_netstream_data_t *sslsock = (php_openssl_netstream_data_t *)stream->abstract;
	if (!sslsock || !sslsock->session_callbacks) {
		*copy = 0;
		return NULL;
	}

	zval args[2];
	zval retval;

	ZVAL_RES(&args[0], stream->res);
	ZVAL_STRINGL(&args[1], (char *)session_id, session_id_len);

	SSL_SESSION *session = NULL;

	bool originally_no_fclose = stream->flags & PHP_STREAM_FLAG_NO_FCLOSE;
	stream->flags |= PHP_STREAM_FLAG_NO_FCLOSE;
	zend_call_known_fcc(&sslsock->session_callbacks->get_cb, &retval, 2, args, NULL);
	if (!originally_no_fclose) {
		stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
	}
	zval_ptr_dtor(&args[1]);

	if (php_openssl_is_session_ce(&retval)) {
		/* Get session from object and increment ref since OpenSSL will own it */
		php_openssl_session_object *obj = Z_OPENSSL_SESSION_P(&retval);
		if (obj->session) {
			SSL_SESSION_up_ref(obj->session);
			session = obj->session;
		}
	} else if (!Z_ISUNDEF(retval) && Z_TYPE(retval) != IS_NULL) {
		zend_type_error("session_get_cb return type must be null or Openssl\\Session");
	}

	zval_ptr_dtor(&retval);

	*copy = 0;
	return session;
}

/**
 * OpenSSL remove session callback - called when a session is evicted from cache
 */
static void php_openssl_session_remove_cb(SSL_CTX *ctx, SSL_SESSION *session)
{
	php_stream *stream = (php_stream *)SSL_CTX_get_ex_data(ctx, php_openssl_get_ctx_stream_data_index());
	if (!stream) {
		return;
	}

	php_openssl_netstream_data_t *sslsock = (php_openssl_netstream_data_t *)stream->abstract;
	if (!sslsock || !sslsock->session_callbacks) {
		return;
	}

	unsigned int session_id_len = 0;
	const unsigned char *session_id = SSL_SESSION_get_id(session, &session_id_len);

	zval args[2];

	/* Nothing else holds the stream when another stream sharing the ctx is doing the I/O. */
	ZVAL_RES(&args[0], stream->res);
	GC_ADDREF(stream->res);
	ZVAL_STRINGL(&args[1], (char *)session_id, session_id_len);

	bool originally_no_fclose = stream->flags & PHP_STREAM_FLAG_NO_FCLOSE;
	stream->flags |= PHP_STREAM_FLAG_NO_FCLOSE;
	zend_call_known_fcc(&sslsock->session_callbacks->remove_cb, NULL, 2, args, NULL);
	if (!originally_no_fclose) {
		stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
	}
	zval_ptr_dtor(&args[0]);
	zval_ptr_dtor(&args[1]);
}


enum php_openssl_session_callback_type {
	PHP_OPENSSL_NEW_CB,
	PHP_OPENSSL_GET_CB,
	PHP_OPENSSL_REMOVE_CB,
};
/**
 * Validate callable and allocate callback structure if needed.
 */
static zend_result php_openssl_validate_and_allocate_session_callback(
		php_stream *stream,
		php_openssl_netstream_data_t *sslsock, const zval *callable,
		enum php_openssl_session_callback_type cb_type, bool is_persistent)
{
	char *is_callable_error = NULL;
	const char *callback_name;

	switch (cb_type) {
		case PHP_OPENSSL_NEW_CB:
			callback_name = "session_new_cb";
			break;
		case PHP_OPENSSL_GET_CB:
			callback_name = "session_get_cb";
			break;
		case PHP_OPENSSL_REMOVE_CB:
			callback_name = "session_remove_cb";
			break;
	}

	/* Callbacks not supported for persistent streams */
	if (is_persistent) {
		php_stream_warn(stream, PersistentNotSupported,
				"%s is not supported for persistent streams", callback_name);
		return FAILURE;
	}

	/* Validate callable */
	zend_fcall_info_cache fcc;
	if (!zend_is_callable(callable, &fcc, &is_callable_error)) {
		zend_type_error("%s must be a valid callback, %s", callback_name, is_callable_error);
		efree(is_callable_error);
		return FAILURE;
	}

	/* Allocate callback structure if not already allocated */
	if (!sslsock->session_callbacks) {
		sslsock->session_callbacks = (php_openssl_session_callbacks_t *)pecalloc(
				1, sizeof(php_openssl_session_callbacks_t), is_persistent);
		sslsock->session_callbacks->refcount = 1;
	}

	zend_fcc_addref(&fcc);
	switch (cb_type) {
		case PHP_OPENSSL_NEW_CB:
			sslsock->session_callbacks->new_cb = fcc;
			break;
		case PHP_OPENSSL_GET_CB:
			sslsock->session_callbacks->get_cb = fcc;
			break;
		case PHP_OPENSSL_REMOVE_CB:
			sslsock->session_callbacks->remove_cb = fcc;
			break;
	}

	return SUCCESS;
}

/**
 * Configure session resumption options for client connections
 */
static zend_result php_openssl_setup_client_session(php_stream *stream,
		php_openssl_netstream_data_t *sslsock)
{
	zval *val;
	bool enable_client_cache = false;
	bool is_persistent = php_stream_is_persistent(stream);

	if (GET_VER_OPT("session_data")) {
		if (php_openssl_is_session_ce(val)) {
			enable_client_cache = true;
		} else if (Z_TYPE_P(val) != IS_NULL) {
			zend_type_error("session_data must be an Openssl\\Session instance");
			return FAILURE;
		}
	}

	if (GET_VER_OPT("session_new_cb")) {
		if (FAILURE == php_openssl_validate_and_allocate_session_callback(
				stream, sslsock, val, PHP_OPENSSL_NEW_CB, is_persistent)) {
			return FAILURE;
		}

		SSL_CTX_sess_set_new_cb(sslsock->ctx, php_openssl_session_new_cb);
		enable_client_cache = true;
	}

	if (enable_client_cache) {
		SSL_CTX_set_session_cache_mode(sslsock->ctx,
				SSL_SESS_CACHE_CLIENT | SSL_SESS_CACHE_NO_INTERNAL);
	}

	return SUCCESS;
}

static bool php_openssl_is_session_cache_enabled(php_stream *stream, bool internal_only)
{
	zval *val;

	if (GET_VER_OPT("session_cache")) {
		return zend_is_true(val);
	}

	if (internal_only) {
		return false;
	}

	return GET_VER_OPT("session_get_cb");
}

/**
 * Configure session resumption options for server connections
 */
static zend_result php_openssl_setup_server_session(php_stream *stream,
		php_openssl_netstream_data_t *sslsock)
{
	zval *val;
	bool has_get_cb = false;
	bool has_new_cb = false;
	bool has_remove_cb = false;
	bool has_session_id_context = false;
	bool is_persistent = php_stream_is_persistent(stream);

	/* Check for session_get_cb first (determines cache mode) */
	if (GET_VER_OPT("session_get_cb")) {
		if (FAILURE == php_openssl_validate_and_allocate_session_callback(
				stream, sslsock, val, PHP_OPENSSL_GET_CB, is_persistent)) {
			return FAILURE;
		}
		has_get_cb = true;
	}

	if (GET_VER_OPT("session_id_context")) {
		if (Z_TYPE_P(val) != IS_STRING || Z_STRLEN_P(val) == 0) {
			zend_type_error("session_id_context must be a non empty string");
			return FAILURE;
		}
		SSL_CTX_set_session_id_context(sslsock->ctx, (const unsigned char *) Z_STRVAL_P(val),
				Z_STRLEN_P(val));
		has_session_id_context = true;
	}

	/* Check for session_new_cb */
	if (GET_VER_OPT("session_new_cb")) {
		if (FAILURE == php_openssl_validate_and_allocate_session_callback(
				stream, sslsock, val, PHP_OPENSSL_NEW_CB, is_persistent)) {
			return FAILURE;
		}
		has_new_cb = true;

		if (!has_session_id_context &&
				(SSL_CTX_get_verify_mode(sslsock->ctx) & SSL_VERIFY_PEER) != 0) {
			zend_value_error("session_id_context must be set if session_new_cb is set");
			return FAILURE;
		}
	}

	/* Validate: if session_get_cb is provided, session_new_cb is required */
	if (has_get_cb && !has_new_cb) {
		zend_value_error("session_new_cb is required when session_get_cb is provided");
		return FAILURE;
	}

	/* Check for session_remove_cb (optional) */
	if (GET_VER_OPT("session_remove_cb")) {
		if (FAILURE == php_openssl_validate_and_allocate_session_callback(
				stream, sslsock, val, PHP_OPENSSL_REMOVE_CB, is_persistent)) {
			return FAILURE;
		}

		has_remove_cb = true;
	}

	/* Configure cache mode based on whether external callbacks are provided */
	if (has_get_cb) {
		/* External cache mode - disable internal cache */
		SSL_CTX_set_session_cache_mode(sslsock->ctx,
				SSL_SESS_CACHE_SERVER | SSL_SESS_CACHE_NO_INTERNAL);

		/* Set callbacks */
		SSL_CTX_sess_set_new_cb(sslsock->ctx, php_openssl_session_new_cb);
		SSL_CTX_sess_set_get_cb(sslsock->ctx, php_openssl_session_get_cb);

		if (has_remove_cb) {
			SSL_CTX_sess_set_remove_cb(sslsock->ctx, php_openssl_session_remove_cb);
		}

		// Disable tickets (they won't work anyway) and warn if explicitly enabled
		SSL_CTX_set_options(sslsock->ctx, SSL_OP_NO_TICKET);
		if (GET_VER_OPT("no_ticket") && !zend_is_true(val)) {
			zend_value_error("Session tickets cannot be enabled when session_get_cb is set");
		}
	} else if (php_openssl_is_session_cache_enabled(stream, true)) {
		if (!has_session_id_context &&
				(SSL_CTX_get_verify_mode(sslsock->ctx) & SSL_VERIFY_PEER) != 0) {
			zend_value_error("session_id_context must be set for internal session cache");
		}

		 /* Internal cache mode */
		SSL_CTX_set_session_cache_mode(sslsock->ctx, SSL_SESS_CACHE_SERVER);

		/* Handle session_cache_size */
		if (GET_VER_OPT("session_cache_size")) {
			zend_long cache_size = zval_get_long(val);
			if (cache_size > 0) {
				SSL_CTX_sess_set_cache_size(sslsock->ctx, cache_size);
			} else {
				zend_value_error("session_cache_size must be positive");
			}
		} else {
			/* Default cache size from RFC */
			SSL_CTX_sess_set_cache_size(sslsock->ctx, 20480);
		}

		/* Handle session_timeout */
		if (GET_VER_OPT("session_timeout")) {
			zend_long timeout = zval_get_long(val);
			if (timeout > 0) {
				SSL_CTX_set_timeout(sslsock->ctx, timeout);
			} else {
				zend_value_error("session_timeout must be positive");
			}
		} else {
			/* Default timeout from RFC */
			SSL_CTX_set_timeout(sslsock->ctx, 300);
		}

		/* Optional notification callback for internal cache */
		if (has_new_cb) {
			SSL_CTX_sess_set_new_cb(sslsock->ctx, php_openssl_session_new_cb);
		}
	} else {
		/* Session caching disabled */
		SSL_CTX_set_session_cache_mode(sslsock->ctx, SSL_SESS_CACHE_OFF);
	}

	return SUCCESS;
}

static zend_result php_openssl_apply_client_session_data(php_stream *stream,
		php_openssl_netstream_data_t *sslsock)
{
	zval *val;

	if (GET_VER_OPT("session_data")) {
		SSL_SESSION *session = NULL;
		bool needs_free = false;

		if (php_openssl_is_session_ce(val)) {
			session = php_openssl_session_from_zval(val);
			if (!session) {
				// TODO: Should this be a TypeError?
				php_stream_warn(stream, Generic,
						"Invalid Openssl\\Session object, falling back to full handshake");
				return FAILURE;
			}
			/* Object owns the session, we just borrow it */
			needs_free = false;
		} else if (Z_TYPE_P(val) != IS_NULL) {
			zend_type_error("session_data must be an Openssl\\Session instance");
			return FAILURE;
		}

		if (session) {
			if (SSL_set_session(sslsock->ssl_handle, session) != 1) {
				php_stream_warn(stream, ResumptionFailed,
						"Failed to set session for resumption, falling back to full handshake");
				if (needs_free) {
					SSL_SESSION_free(session);
				}
				ERR_clear_error();
				return FAILURE;
			}

			if (needs_free) {
				SSL_SESSION_free(session);
			}
		}
	}

	return SUCCESS;
}

static zend_result php_openssl_create_server_ctx(php_stream *stream,
		php_openssl_netstream_data_t *sslsock, int method_flags)
{
	zval *val;
	zend_long min_version = 0;
	zend_long max_version = 0;

	GET_VER_OPT_LONG("min_proto_version", min_version);
	GET_VER_OPT_LONG("max_proto_version", max_version);
#ifndef HAVE_TLS13
	if (php_openssl_is_tls13_required(method_flags, min_version)) {
		php_stream_warn(stream, ProtocolUnsupported,
			"TLSv1.3 support is not compiled into the OpenSSL library against which PHP is linked");
		return FAILURE;
	}
#endif

	const SSL_METHOD *method = sslsock->is_client ? SSLv23_client_method() : SSLv23_server_method();
	sslsock->ctx = SSL_CTX_new(method);

	if (sslsock->ctx == NULL) {
		php_stream_warn(stream, CreateFailed, "SSL context creation failure");
		return FAILURE;
	}

	SSL_CTX_set_ex_data(sslsock->ctx, php_openssl_get_ctx_stream_data_index(), stream);

	method_flags = php_openssl_get_proto_version_flags(method_flags, min_version, max_version);
	int ssl_ctx_options = SSL_OP_ALL;

	if (GET_VER_OPT("no_ticket") && zend_is_true(val)) {
		ssl_ctx_options |= SSL_OP_NO_TICKET;
	}
	if (GET_VER_OPT("num_tickets")) {
		zend_long num_tickets = zval_get_long(val);
		if (num_tickets >= 0) {
			SSL_CTX_set_num_tickets(sslsock->ctx, num_tickets);
		}
	}

	ssl_ctx_options &= ~SSL_OP_DONT_INSERT_EMPTY_FRAGMENTS;

#ifdef SSL_OP_IGNORE_UNEXPECTED_EOF
	/* Only for OpenSSL 3+ to keep OpenSSL 1.1.1 behavior */
	ssl_ctx_options |= SSL_OP_IGNORE_UNEXPECTED_EOF;
#endif

	if (!GET_VER_OPT("disable_compression") || zend_is_true(val)) {
		ssl_ctx_options |= SSL_OP_NO_COMPRESSION;
	}

	bool verify_peer = false;
	if (GET_VER_OPT("verify_peer") && !zend_is_true(val)) {
		php_openssl_disable_peer_verification(sslsock->ctx, stream);
	} else {
		verify_peer = true;
		if (FAILURE == php_openssl_enable_peer_verification(sslsock->ctx, stream)) {
			goto fail;
		}
	}

	/* callback for the passphrase (for localcert) */
	if (GET_VER_OPT("passphrase")) {
		SSL_CTX_set_default_passwd_cb_userdata(sslsock->ctx, stream);
		SSL_CTX_set_default_passwd_cb(sslsock->ctx, php_openssl_passwd_callback);
	}

	if (FAILURE == php_openssl_set_cipher_list(stream, sslsock->ctx)) {
		goto fail;
	}

	if (GET_VER_OPT("security_level")) {
		zend_long lval = zval_get_long(val);
		if (lval < 0 || lval > 5) {
			// TODO: Should this be a ValueError?
			php_stream_warn(stream, Generic, "Security level must be between 0 and 5");
		}
#ifdef HAVE_SEC_LEVEL
		SSL_CTX_set_security_level(sslsock->ctx, lval);
#endif
	}

	char *alpn_protocols = NULL;
	GET_VER_OPT_STRING("alpn_protocols", alpn_protocols);
	if (alpn_protocols) {
#ifdef HAVE_TLS_ALPN
		{
			unsigned short alpn_len;
			unsigned char *alpn = php_openssl_alpn_protos_parse(&alpn_len, alpn_protocols);

			if (alpn == NULL) {
				php_stream_warn(stream, DecodingFailed, "Failed parsing comma-separated TLS ALPN protocol string");
				goto fail;
			}
			if (sslsock->is_client) {
				if (SSL_CTX_set_alpn_protos(sslsock->ctx, alpn, alpn_len)) {
					php_stream_warn(stream, DecodingFailed, "Failed setting TLS ALPN protocols, protocol names must not be empty");
					efree(alpn);
					goto fail;
				}
			} else {
				sslsock->alpn_ctx.data = (unsigned char *) pestrndup((const char*)alpn, alpn_len, php_stream_is_persistent(stream));
				sslsock->alpn_ctx.len = alpn_len;
				SSL_CTX_set_alpn_select_cb(sslsock->ctx, php_openssl_server_alpn_callback, NULL);
			}

			efree(alpn);
		}
#else
		php_stream_warn(stream, ProtocolUnsupported,
			"alpn_protocols support is not compiled into the OpenSSL library against which PHP is linked");
#endif
	}

	if (FAILURE == php_openssl_set_local_cert(sslsock->ctx, stream)) {
		goto fail;
	}

	SSL_CTX_set_options(sslsock->ctx, ssl_ctx_options);

	SSL_CTX_set_min_proto_version(sslsock->ctx, php_openssl_get_min_proto_version(method_flags));
	SSL_CTX_set_max_proto_version(sslsock->ctx, php_openssl_get_max_proto_version(method_flags));


	if (sslsock->is_client) {
		if (FAILURE == php_openssl_setup_client_session(stream, sslsock)) {
			goto fail;
		}
		if (FAILURE == php_openssl_setup_client_psk(stream, sslsock)) {
			goto fail;
		}
#ifdef HAVE_TLS13
		if (FAILURE == php_openssl_setup_client_early_data(stream, sslsock)) {
			goto fail;
		}
#endif
	} else if (PHP_STREAM_CONTEXT(stream)) {
		if (FAILURE == php_openssl_setup_server_session(stream, sslsock)) {
			goto fail;
		}
		if (FAILURE == php_openssl_setup_server_psk(stream, sslsock)) {
			goto fail;
		}
#ifdef HAVE_TLS13
		if (FAILURE == php_openssl_setup_server_early_data(stream, sslsock)) {
			goto fail;
		}
#endif
		if (FAILURE == php_openssl_set_server_specific_opts(stream, sslsock->ctx)) {
			goto fail;
		}
	}

#ifdef HAVE_TLS_SNI
	/* Enable server-side SNI */
	if (!sslsock->is_client && php_openssl_enable_server_sni(stream, sslsock, verify_peer) == FAILURE) {
		goto fail;
	}
#endif

	return SUCCESS;

fail:
	SSL_CTX_free(sslsock->ctx);
	sslsock->ctx = NULL;
#ifdef HAVE_TLS_ALPN
	if (sslsock->alpn_ctx.data) {
		pefree(sslsock->alpn_ctx.data, php_stream_is_persistent(stream));
		sslsock->alpn_ctx.data = NULL;
	}
#endif
	return FAILURE;
}

static zend_result php_openssl_setup_crypto(php_stream *stream,
		php_openssl_netstream_data_t *sslsock,
		php_stream_xport_crypto_param *cparam) /* {{{ */
{
	if (sslsock->ssl_handle) {
		if (sslsock->s.is_blocked) {
			php_stream_warn(stream, Generic, "SSL/TLS already set-up for this stream");
			return FAILURE;
		} else {
			return SUCCESS;
		}
	}

	ERR_clear_error();

	/* We need to do slightly different things based on client/server method
	 * so let's remember which method was selected */
	sslsock->is_client = cparam->inputs.method & STREAM_CRYPTO_IS_CLIENT;
	int method_flags = cparam->inputs.method & ~STREAM_CRYPTO_IS_CLIENT;

	/* Re-use SSL_CTX if session is set */
	if (cparam->inputs.session) {
		php_openssl_netstream_data_t *parent_sslsock;

		if (cparam->inputs.session->ops != &php_openssl_socket_ops) {
			php_stream_warn(stream, SslNotSupported, "Supplied session stream must be an SSL enabled stream");
		} else if ((parent_sslsock = cparam->inputs.session->abstract)->ctx == NULL) {
			php_stream_warn(stream, SslNotSupported, "Supplied SSL session stream is not set up");
		} else if (sslsock->is_client && parent_sslsock->ssl_handle == NULL) {
			php_stream_warn(stream, SslNotSupported, "Supplied SSL session stream is not initialized");
		} else if (php_stream_is_persistent(stream) &&
			  (parent_sslsock->session_callbacks
			   || parent_sslsock->psk_callbacks
#if defined(HAVE_TLS13)
			   || parent_sslsock->early_data_callbacks
#endif
			  )) {
			php_stream_warn(stream, PersistentNotSupported, "Supplied SSL session stream with callbacks is not supported for persistent streams");
		} else {
			SSL_CTX_up_ref(parent_sslsock->ctx);
			sslsock->ctx = parent_sslsock->ctx;
#ifdef HAVE_TLS_ALPN
			if (parent_sslsock->alpn_ctx.data) {
				if (sslsock->alpn_ctx.data) {
					pefree(sslsock->alpn_ctx.data, php_stream_is_persistent(stream));
				}
				sslsock->alpn_ctx.data = (unsigned char *) pestrndup((const char *) parent_sslsock->alpn_ctx.data,
					parent_sslsock->alpn_ctx.len, php_stream_is_persistent(stream));
				sslsock->alpn_ctx.len = parent_sslsock->alpn_ctx.len;
			}
#endif
			if (parent_sslsock->session_callbacks) {
				parent_sslsock->session_callbacks->refcount++;
				sslsock->session_callbacks = parent_sslsock->session_callbacks;
			}
			if (parent_sslsock->psk_callbacks) {
				parent_sslsock->psk_callbacks->refcount++;
				sslsock->psk_callbacks = parent_sslsock->psk_callbacks;
			}
#ifdef HAVE_TLS13
			if (parent_sslsock->early_data_callbacks) {
				parent_sslsock->early_data_callbacks->refcount++;
				sslsock->early_data_callbacks = parent_sslsock->early_data_callbacks;
			}
#endif

			sslsock->ssl_handle = SSL_new(sslsock->ctx);
			if (!sslsock->ssl_handle) {
				php_stream_warn(stream, CreateFailed, "SSL handle creation failure");
				SSL_CTX_free(sslsock->ctx);
				sslsock->ctx = NULL;
				return FAILURE;
			}

			SSL_set_ex_data(sslsock->ssl_handle, php_openssl_get_ssl_stream_data_index(), stream);
#ifdef HAVE_TLS_SNI
			php_openssl_share_server_sni(stream, sslsock, parent_sslsock);
#endif

			if (!SSL_set_fd(sslsock->ssl_handle, sslsock->s.socket)) {
				php_openssl_handle_ssl_error(stream, 0, true);
			}

			if (sslsock->is_client) {
				if (SSL_copy_session_id(sslsock->ssl_handle, parent_sslsock->ssl_handle)) {
					SSL_CTX_set_session_cache_mode(sslsock->ctx, SSL_SESS_CACHE_CLIENT);
				} else {
					php_stream_warn(stream, CreateFailed, "SSL session copying failed creation failure");
				}
			}

			return SUCCESS;
		}
	}

	if (php_openssl_create_server_ctx(stream, sslsock, method_flags) == FAILURE) {
		return FAILURE;
	}

	sslsock->ssl_handle = SSL_new(sslsock->ctx);

	if (sslsock->ssl_handle == NULL
		|| !SSL_set_ex_data(sslsock->ssl_handle, php_openssl_get_ssl_stream_data_index(), stream)) {
		php_stream_warn(stream, CreateFailed, "SSL handle creation failure");
		SSL_free(sslsock->ssl_handle);
		sslsock->ssl_handle = NULL;
		SSL_CTX_free(sslsock->ctx);
		sslsock->ctx = NULL;
#ifdef HAVE_TLS_ALPN
		if (sslsock->alpn_ctx.data) {
			pefree(sslsock->alpn_ctx.data, php_stream_is_persistent(stream));
			sslsock->alpn_ctx.data = NULL;
		}
#endif
		return FAILURE;
	}

	if (!SSL_set_fd(sslsock->ssl_handle, sslsock->s.socket)) {
		php_openssl_handle_ssl_error(stream, 0, true);
	}

	return SUCCESS;
}
/* }}} */

static int php_openssl_capture_peer_certs(php_stream *stream,
		php_openssl_netstream_data_t *sslsock, X509 *peer_cert) /* {{{ */
{
	zval *val, zcert;
	php_openssl_certificate_object *cert_object;
	int cert_captured = 0;

	if (NULL != (val = php_stream_context_get_option(PHP_STREAM_CONTEXT(stream),
			"ssl", "capture_peer_cert")) &&
		zend_is_true(val)
	) {
		object_init_ex(&zcert, php_openssl_certificate_ce);
		cert_object = Z_OPENSSL_CERTIFICATE_P(&zcert);
		cert_object->x509 = peer_cert;

		php_stream_context_set_option(PHP_STREAM_CONTEXT(stream), "ssl", "peer_certificate", &zcert);
		zval_ptr_dtor(&zcert);
		cert_captured = 1;
	}

	if (NULL != (val = php_stream_context_get_option(PHP_STREAM_CONTEXT(stream),
			"ssl", "capture_peer_cert_chain")) &&
		zend_is_true(val)
	) {
		zval arr;
		STACK_OF(X509) *chain;

		chain = SSL_get_peer_cert_chain(sslsock->ssl_handle);

		if (chain && sk_X509_num(chain) > 0) {
			int i;
			array_init(&arr);

			for (i = 0; i < sk_X509_num(chain); i++) {
				X509 *mycert = X509_dup(sk_X509_value(chain, i));

				object_init_ex(&zcert, php_openssl_certificate_ce);
				cert_object = Z_OPENSSL_CERTIFICATE_P(&zcert);
				cert_object->x509 = mycert;
				add_next_index_zval(&arr, &zcert);
			}

		} else {
			ZVAL_NULL(&arr);
		}

		php_stream_context_set_option(PHP_STREAM_CONTEXT(stream), "ssl", "peer_certificate_chain", &arr);
		zval_ptr_dtor(&arr);
	}

	return cert_captured;
}
/* }}} */

static zend_result php_openssl_set_blocking(php_openssl_netstream_data_t *sslsock, int block)
{
	zend_result result = php_set_sock_blocking(sslsock->s.socket, block);
	if (EXPECTED(SUCCESS == result)) {
		sslsock->s.is_blocked = block;
	}
	return result;
}

#ifdef HAVE_TLS13
/* Send pending client early data (0-RTT), then connect. Returns like SSL_connect(). */
static int php_openssl_handshake_client_early_data(php_openssl_netstream_data_t *sslsock)
{
	while (sslsock->early_data_state == PHP_OPENSSL_EARLY_DATA_ACTIVE) {
		size_t written = 0;
		int ret = SSL_write_early_data(sslsock->ssl_handle,
				ZSTR_VAL(sslsock->early_data_send) + sslsock->early_data_offset,
				ZSTR_LEN(sslsock->early_data_send) - sslsock->early_data_offset,
				&written);
		if (ret <= 0) {
			return ret;
		}
		sslsock->early_data_offset += written;
		if (sslsock->early_data_offset >= ZSTR_LEN(sslsock->early_data_send)) {
			sslsock->early_data_state = PHP_OPENSSL_EARLY_DATA_DONE;
		}
	}

	return SSL_connect(sslsock->ssl_handle);
}

/* Receive server early data (0-RTT) chunk by chunk, then accept. Returns like SSL_accept(). */
static int php_openssl_handshake_server_early_data(php_stream *stream,
		php_openssl_netstream_data_t *sslsock)
{
	unsigned char buf[PHP_OPENSSL_EARLY_DATA_CHUNK];

	while (sslsock->early_data_state == PHP_OPENSSL_EARLY_DATA_ACTIVE) {
		size_t readbytes = 0;
		int ret = SSL_read_early_data(sslsock->ssl_handle, buf, sizeof(buf), &readbytes);

		if (ret == SSL_READ_EARLY_DATA_ERROR) {
			/* Caller inspects SSL_get_error() for WANT_READ/WRITE or error */
			return 0;
		}

		if (ret == SSL_READ_EARLY_DATA_SUCCESS) {
			if (readbytes > 0 && sslsock->early_data_callbacks
					&& ZEND_FCC_INITIALIZED(sslsock->early_data_callbacks->read_cb)) {
				zval args[2];
				ZVAL_RES(&args[0], stream->res);
				ZVAL_STRINGL(&args[1], (char *) buf, readbytes);
				bool originally_no_fclose = stream->flags & PHP_STREAM_FLAG_NO_FCLOSE;
				stream->flags |= PHP_STREAM_FLAG_NO_FCLOSE;
				zend_call_known_fcc(&sslsock->early_data_callbacks->read_cb,
						NULL, 2, args, NULL);
				if (!originally_no_fclose) {
					stream->flags ^= PHP_STREAM_FLAG_NO_FCLOSE;
				}
				zval_ptr_dtor(&args[1]);
			}
			continue;
		}

		/* SSL_READ_EARLY_DATA_FINISH */
		sslsock->early_data_state = PHP_OPENSSL_EARLY_DATA_DONE;
	}

	return SSL_accept(sslsock->ssl_handle);
}
#endif

/* Perform one handshake step, processing early data (0-RTT) first when active. */
static int php_openssl_do_handshake(php_stream *stream, php_openssl_netstream_data_t *sslsock)
{
#ifdef HAVE_TLS13
	if (sslsock->early_data_state == PHP_OPENSSL_EARLY_DATA_ACTIVE) {
		return sslsock->is_client
			? php_openssl_handshake_client_early_data(sslsock)
			: php_openssl_handshake_server_early_data(stream, sslsock);
	}
#endif

	return sslsock->is_client
		? SSL_connect(sslsock->ssl_handle)
		: SSL_accept(sslsock->ssl_handle);
}

static int php_openssl_enable_crypto(php_stream *stream,
		php_openssl_netstream_data_t *sslsock,
		php_stream_xport_crypto_param *cparam) /* {{{ */
{
	int n;
	int retry = 1;
	int cert_captured = 0;
	X509 *peer_cert;

	sslsock->last_status = STREAM_CRYPTO_STATUS_NONE;

	if (cparam->inputs.activate && !sslsock->ssl_active) {
		struct timeval start_time, *timeout;
		bool blocked = sslsock->s.is_blocked, has_timeout = false;

		if (!sslsock->state_set) {
#ifdef PHP_OPENSSL_TLS_DEBUG
			BIO *b_out = BIO_new_fp(stdout, BIO_NOCLOSE | BIO_FP_TEXT);
			SSL_set_msg_callback(sslsock->ssl_handle, SSL_trace);
			SSL_set_msg_callback_arg(sslsock->ssl_handle, b_out);
#endif
			if (sslsock->is_client) {
				/* Set session data for client */
				if (php_openssl_apply_client_session_data(stream, sslsock) == FAILURE) {
					return -1;
				}
#ifdef HAVE_TLS_SNI
				php_openssl_enable_client_sni(stream, sslsock);
#endif
				SSL_set_connect_state(sslsock->ssl_handle);
#ifdef HAVE_TLS13
				/* Only send early data if the resumed session allows it */
				if (sslsock->early_data_send != NULL) {
					SSL_SESSION *sess = SSL_get_session(sslsock->ssl_handle);
					if (sess != NULL && SSL_SESSION_get_max_early_data(sess) > 0) {
						sslsock->early_data_state = PHP_OPENSSL_EARLY_DATA_ACTIVE;
					}
				}
#endif
			} else {
				php_openssl_init_server_reneg_limit(stream, sslsock);
				SSL_set_accept_state(sslsock->ssl_handle);
#ifdef HAVE_TLS13
				if (SSL_get_max_early_data(sslsock->ssl_handle) > 0) {
					sslsock->early_data_state = PHP_OPENSSL_EARLY_DATA_ACTIVE;
				}
#endif
			}
			sslsock->state_set = 1;
		}

		SSL_set_mode(sslsock->ssl_handle, SSL_MODE_RELEASE_BUFFERS);

		if (SUCCESS == php_openssl_set_blocking(sslsock, 0)) {
			/* The following mode are added only if we are able to change socket
			 * to non blocking mode which is also used for read and write */
			SSL_set_mode(sslsock->ssl_handle, SSL_MODE_ENABLE_PARTIAL_WRITE | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER);
		}

		timeout = sslsock->is_client ? &sslsock->connect_timeout : &sslsock->s.timeout;
		has_timeout = !sslsock->s.is_blocked && (timeout->tv_sec > 0 || (timeout->tv_sec == 0 && timeout->tv_usec));
		/* gettimeofday is not monotonic; using it here is not strictly correct */
		if (has_timeout) {
			gettimeofday(&start_time, NULL);
		}

		do {
			struct timeval cur_time, elapsed_time;

			ERR_clear_error();
			n = php_openssl_do_handshake(stream, sslsock);

			if (has_timeout) {
				gettimeofday(&cur_time, NULL);
				elapsed_time = php_openssl_subtract_timeval(cur_time, start_time);

				if (php_openssl_compare_timeval( elapsed_time, *timeout) > 0) {
					php_openssl_set_blocking(sslsock, blocked);
					php_stream_warn(stream, TimeOut, "SSL: Handshake timed out");
					return -1;
				}
			}

			if (n <= 0) {
				/* in case of SSL_ERROR_WANT_READ/WRITE, do not retry in non-blocking mode */
				retry = php_openssl_handle_ssl_error(stream, n, blocked);
				if (retry) {
					/* wait until something interesting happens in the socket. It may be a
					 * timeout. Also consider the unlikely of possibility of a write block  */
					int err = SSL_get_error(sslsock->ssl_handle, n);
					struct timeval left_time;

					if (has_timeout) {
						left_time = php_openssl_subtract_timeval(*timeout, elapsed_time);
					}
					php_pollfd_for(sslsock->s.socket, (err == SSL_ERROR_WANT_READ) ?
						(POLLIN|POLLPRI) : POLLOUT, has_timeout ? &left_time : NULL);
				}
			} else {
				retry = 0;
			}
		} while (retry);

		if (sslsock->s.is_blocked != blocked) {
			php_openssl_set_blocking(sslsock, blocked);
		}

		if (n == 1) {
			peer_cert = SSL_get_peer_certificate(sslsock->ssl_handle);
			if (peer_cert && PHP_STREAM_CONTEXT(stream)) {
				cert_captured = php_openssl_capture_peer_certs(stream, sslsock, peer_cert);
			}

			if (FAILURE == php_openssl_apply_peer_verification_policy(sslsock->ssl_handle, peer_cert, stream)) {
				SSL_shutdown(sslsock->ssl_handle);
				n = -1;
			} else {
				sslsock->ssl_active = 1;
			}
		} else if (errno == EAGAIN) {
			n = 0;
		} else {
			n = -1;
			/* We want to capture the peer cert even if verification fails*/
			peer_cert = SSL_get_peer_certificate(sslsock->ssl_handle);
			if (peer_cert && PHP_STREAM_CONTEXT(stream)) {
				cert_captured = php_openssl_capture_peer_certs(stream, sslsock, peer_cert);
			}
		}

		if (n && peer_cert && cert_captured == 0) {
			X509_free(peer_cert);
		}

		return n;

	} else if (!cparam->inputs.activate && sslsock->ssl_active) {
		/* deactivate - common for server/client */
		SSL_shutdown(sslsock->ssl_handle);
		sslsock->ssl_active = 0;
	}

	return -1;
}
/* }}} */

static ssize_t php_openssl_sockop_read(php_stream *stream, char *buf, size_t count) /* {{{ */
{
	return php_openssl_sockop_io( 1, stream, buf, count );
}
/* }}} */

static ssize_t php_openssl_sockop_write(php_stream *stream, const char *buf, size_t count) /* {{{ */
{
	return php_openssl_sockop_io( 0, stream, (char*)buf, count );
}
/* }}} */

/**
 * Factored out common functionality (blocking, timeout, loop management) for read and write.
 * Perform IO (read or write) to an SSL socket. If we have a timeout, we switch to non-blocking mode
 * for the duration of the operation, using select to do our waits. If we time out, or we have an error
 * report that back to PHP
 */
static ssize_t php_openssl_sockop_io(int read, php_stream *stream, char *buf, size_t count) /* {{{ */
{
	php_openssl_netstream_data_t *sslsock = (php_openssl_netstream_data_t*)stream->abstract;

	/* Only do this if SSL is active. */
	if (sslsock->ssl_active) {
		/* We have already returned some buffered data. Don't retry and don't
		 * block. We're just trying to fill the buffer more, but the stream might
		 * be empty, so we don't want to wait in vain. */
		bool supplemental = stream->has_buffered_data;
		int retry = !supplemental;
		struct timeval start_time;
		struct timeval *timeout = NULL;
		bool began_blocked = sslsock->s.is_blocked;
		bool has_timeout = false;
		int nr_bytes = 0;

		/* prevent overflow in openssl */
		if (count > INT_MAX) {
			count = INT_MAX;
		}

		/* never use a timeout with non-blocking sockets */
		if (began_blocked && !supplemental) {
			timeout = &sslsock->s.timeout;
			/* timed_out describes the last read that could wait, as for plain sockets */
			if (read) {
				sslsock->s.timeout_event = 0;
			}
		}

		if (timeout || supplemental) {
			php_openssl_set_blocking(sslsock, 0);
		}

		if (!sslsock->s.is_blocked && timeout && (timeout->tv_sec > 0 || (timeout->tv_sec == 0 && timeout->tv_usec))) {
			has_timeout = true;
			/* gettimeofday is not monotonic; using it here is not strictly correct */
			gettimeofday(&start_time, NULL);
		}

		/* Main IO loop. */
		do {
			struct timeval cur_time, elapsed_time, left_time;

			/* If we have a timeout to check, figure out how much time has elapsed since we started. */
			if (has_timeout) {
				gettimeofday(&cur_time, NULL);

				/* Determine how much time we've taken so far. */
				elapsed_time = php_openssl_subtract_timeval(cur_time, start_time);

				/* and return an error if we've taken too long. */
				if (php_openssl_compare_timeval(elapsed_time, *timeout) > 0 ) {
					/* If the socket was originally blocking, set it back. */
					if (began_blocked) {
						php_openssl_set_blocking(sslsock, 1);
					}
					sslsock->s.timeout_event = true;
					return -1;
				}
			}

			/* Now, do the IO operation. Don't block if we can't complete... */
			ERR_clear_error();
			sslsock->last_status = STREAM_CRYPTO_STATUS_NONE;
			if (read) {
				nr_bytes = SSL_read(sslsock->ssl_handle, buf, (int)count);

				if (sslsock->reneg && sslsock->reneg->should_close) {
					/* renegotiation rate limiting triggered */
					php_stream_xport_shutdown(stream, (stream_shutdown_t)SHUT_RDWR);
					nr_bytes = 0;
					stream->eof = 1;
					 break;
				}
			} else {
				nr_bytes = SSL_write(sslsock->ssl_handle, buf, (int)count);
			}

			/* Now, how much time until we time out? */
			if (has_timeout) {
				left_time = php_openssl_subtract_timeval( *timeout, elapsed_time );
			}

			/* If we didn't do anything on the last loop (or an error) check to see if we should retry or exit. */
			if (nr_bytes <= 0) {

				/* Get the error code from SSL, and check to see if it's an error or not. */
				int err = SSL_get_error(sslsock->ssl_handle, nr_bytes );
				retry = php_openssl_handle_ssl_error(stream, nr_bytes, false);

				/* If we get this (the above doesn't check) then we'll retry as well. */
				if (errno == EAGAIN && err == SSL_ERROR_WANT_READ && read) {
					retry = 1;
				}
				if (errno == EAGAIN && err == SSL_ERROR_WANT_WRITE && read == 0) {
					retry = 1;
				}

				if (read) {
					/* EOF unless the SSL layer just needs to wait. */
					stream->eof = (retry == 0
						&& err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE
						&& !SSL_pending(sslsock->ssl_handle));
				}

				/* Don't loop indefinitely in non-blocking mode if no data is available */
				if (began_blocked == 0 || supplemental) {
					break;
				}

				/* Now, if we have to wait some time, and we're supposed to be blocking, wait for the socket to become
				 * available. Now, php_pollfd_for uses select to wait up to our time_left value only...
				 */
				if (retry) {
					if (read) {
						php_pollfd_for(sslsock->s.socket, (err == SSL_ERROR_WANT_WRITE) ?
							(POLLOUT|POLLPRI) : (POLLIN|POLLPRI), has_timeout ? &left_time : NULL);
					} else {
						php_pollfd_for(sslsock->s.socket, (err == SSL_ERROR_WANT_READ) ?
							(POLLIN|POLLPRI) : (POLLOUT|POLLPRI), has_timeout ? &left_time : NULL);
					}
				}
			} else {
				/* Else, if we got bytes back, check for possible errors. */
				int err = SSL_get_error(sslsock->ssl_handle, nr_bytes);

				/* If we didn't get any error, then let's return it to PHP. */
				if (err == SSL_ERROR_NONE) {
					break;
				}

				/* Otherwise, we need to wait again (up to time_left or we get an error) */
				if (began_blocked) {
					if (read) {
						php_pollfd_for(sslsock->s.socket, (err == SSL_ERROR_WANT_WRITE) ?
							(POLLOUT|POLLPRI) : (POLLIN|POLLPRI), has_timeout ? &left_time : NULL);
					} else {
						php_pollfd_for(sslsock->s.socket, (err == SSL_ERROR_WANT_READ) ?
							(POLLIN|POLLPRI) : (POLLOUT|POLLPRI), has_timeout ? &left_time : NULL);
					}
				} else if (err == SSL_ERROR_WANT_READ) {
					sslsock->last_status = STREAM_CRYPTO_STATUS_WANT_READ;
				} else if (err == SSL_ERROR_WANT_WRITE) {
					sslsock->last_status = STREAM_CRYPTO_STATUS_WANT_WRITE;
				}
			}

			/* Finally, we keep going until we got data, and an SSL_ERROR_NONE, unless we had an error. */
		} while (retry);

		/* Tell PHP if we read / wrote bytes. */
		if (nr_bytes > 0) {
			php_stream_notify_progress_increment(PHP_STREAM_CONTEXT(stream), nr_bytes, 0);
		}

		/* This might be a supplemental read after consuming buffered data. If
		 * the read returned nothing, ignore status WANT_READ. */
		if (read &&
			supplemental &&
			nr_bytes <= 0 &&
			sslsock->last_status == STREAM_CRYPTO_STATUS_WANT_READ
		) {
			sslsock->last_status = STREAM_CRYPTO_STATUS_NONE;
		}

		/* And if we were originally supposed to be blocking, let's reset the socket to that. */
		if (began_blocked) {
			php_openssl_set_blocking(sslsock, 1);
		}

		return 0 > nr_bytes ? 0 : nr_bytes;
	} else {
		size_t nr_bytes = 0;

		/* This block is if we had no timeout... We will just sit and wait forever on the IO operation. */
		if (read) {
			nr_bytes = php_stream_socket_ops.read(stream, buf, count);
		} else {
			nr_bytes = php_stream_socket_ops.write(stream, buf, count);
		}

		return nr_bytes;
	}
}
/* }}} */

static struct timeval php_openssl_subtract_timeval(struct timeval a, struct timeval b) /* {{{ */
{
	struct timeval difference;

	difference.tv_sec  = a.tv_sec  - b.tv_sec;
	difference.tv_usec = a.tv_usec - b.tv_usec;

	if (a.tv_usec < b.tv_usec) {
		difference.tv_sec  -= 1L;
		difference.tv_usec += 1000000L;
	}

	return difference;
}
/* }}} */

static int php_openssl_compare_timeval( struct timeval a, struct timeval b )
{
	if (a.tv_sec > b.tv_sec || (a.tv_sec == b.tv_sec && a.tv_usec > b.tv_usec) ) {
		return 1;
	} else if( a.tv_sec == b.tv_sec && a.tv_usec == b.tv_usec ) {
		return 0;
	} else {
		return -1;
	}
}

static int php_openssl_sockop_close(php_stream *stream, int close_handle) /* {{{ */
{
	php_openssl_netstream_data_t *sslsock = (php_openssl_netstream_data_t*)stream->abstract;
#ifdef PHP_WIN32
	int n;
#endif
	unsigned i;

	if (close_handle) {
		if (sslsock->ssl_active) {
			SSL_shutdown(sslsock->ssl_handle);
			sslsock->ssl_active = 0;
		}
		if (sslsock->ssl_handle) {
			SSL_free(sslsock->ssl_handle);
			sslsock->ssl_handle = NULL;
		}
		if (sslsock->ctx) {
			/* Clear the ctx stream pointer as the ctx may outlive this stream. */
			if (SSL_CTX_get_ex_data(sslsock->ctx, php_openssl_get_ctx_stream_data_index()) == stream) {
				SSL_CTX_set_ex_data(sslsock->ctx, php_openssl_get_ctx_stream_data_index(), NULL);
			}
			SSL_CTX_free(sslsock->ctx);
			sslsock->ctx = NULL;
		}
#ifdef HAVE_TLS_ALPN
		if (sslsock->alpn_ctx.data) {
			pefree(sslsock->alpn_ctx.data, php_stream_is_persistent(stream));
		}
#endif
#ifdef PHP_WIN32
		if (sslsock->s.socket == -1)
			sslsock->s.socket = SOCK_ERR;
#endif
		if (sslsock->s.socket != SOCK_ERR) {
#ifdef PHP_WIN32
			/* prevent more data from coming in */
			shutdown(sslsock->s.socket, SHUT_RD);

			/* try to make sure that the OS sends all data before we close the connection.
			 * Essentially, we are waiting for the socket to become writeable, which means
			 * that all pending data has been sent.
			 * We use a small timeout which should encourage the OS to send the data,
			 * but at the same time avoid hanging indefinitely.
			 * */
			do {
				n = php_pollfd_for_ms(sslsock->s.socket, POLLOUT, 500);
			} while (n == -1 && php_socket_errno() == EINTR);
#endif
			closesocket(sslsock->s.socket);
			sslsock->s.socket = SOCK_ERR;
		}
	}

	if (sslsock->sni_certs) {
		for (i = 0; i < sslsock->sni_cert_count; i++) {
			if (sslsock->sni_certs[i].ctx) {
				SSL_CTX_free(sslsock->sni_certs[i].ctx);
				pefree(sslsock->sni_certs[i].name, php_stream_is_persistent(stream));
			}
		}
		pefree(sslsock->sni_certs, php_stream_is_persistent(stream));
		sslsock->sni_certs = NULL;
	}

	if (sslsock->url_name) {
		pefree(sslsock->url_name, php_stream_is_persistent(stream));
	}

	if (sslsock->reneg) {
		pefree(sslsock->reneg, php_stream_is_persistent(stream));
	}

	if (sslsock->session_callbacks && --sslsock->session_callbacks->refcount == 0) {
		if (ZEND_FCC_INITIALIZED(sslsock->session_callbacks->new_cb)) {
			zend_fcc_dtor(&sslsock->session_callbacks->new_cb);
		}
		if (ZEND_FCC_INITIALIZED(sslsock->session_callbacks->get_cb)) {
			zend_fcc_dtor(&sslsock->session_callbacks->get_cb);
		}
		if (ZEND_FCC_INITIALIZED(sslsock->session_callbacks->remove_cb)) {
			zend_fcc_dtor(&sslsock->session_callbacks->remove_cb);
		}
		pefree(sslsock->session_callbacks, php_stream_is_persistent(stream));
	}

	if (sslsock->psk_callbacks && --sslsock->psk_callbacks->refcount == 0) {
		if (ZEND_FCC_INITIALIZED(sslsock->psk_callbacks->client_cb)) {
			zend_fcc_dtor(&sslsock->psk_callbacks->client_cb);
		}

		if (ZEND_FCC_INITIALIZED(sslsock->psk_callbacks->server_cb)) {
			zend_fcc_dtor(&sslsock->psk_callbacks->server_cb);
		}
		pefree(sslsock->psk_callbacks, php_stream_is_persistent(stream));
	}

	if (sslsock->psk_identity_buf) {
		efree(sslsock->psk_identity_buf);
	}

#ifdef HAVE_TLS13
	if (sslsock->early_data_callbacks && --sslsock->early_data_callbacks->refcount == 0) {
		if (ZEND_FCC_INITIALIZED(sslsock->early_data_callbacks->read_cb)) {
			zend_fcc_dtor(&sslsock->early_data_callbacks->read_cb);
		}
		pefree(sslsock->early_data_callbacks, php_stream_is_persistent(stream));
	}

	if (sslsock->early_data_send) {
		zend_string_release(sslsock->early_data_send);
	}
#endif

	pefree(sslsock, php_stream_is_persistent(stream));

	return 0;
}
/* }}} */

static int php_openssl_sockop_flush(php_stream *stream) /* {{{ */
{
	return php_stream_socket_ops.flush(stream);
}
/* }}} */

static int php_openssl_sockop_stat(php_stream *stream, php_stream_statbuf *ssb) /* {{{ */
{
	return php_stream_socket_ops.stat(stream, ssb);
}
/* }}} */

static inline int php_openssl_tcp_sockop_accept(php_stream *stream, php_openssl_netstream_data_t *sock,
		php_stream_xport_param *xparam STREAMS_DC)  /* {{{ */
{
	php_sockvals sockvals = {0};
	zval *tmpzval = NULL;

	xparam->outputs.client = NULL;

	if (PHP_STREAM_CONTEXT(stream)) {
		tmpzval = php_stream_context_get_option(PHP_STREAM_CONTEXT(stream), "socket", "tcp_nodelay");
		if (tmpzval != NULL && zend_is_true(tmpzval)) {
			sockvals.mask |= PHP_SOCKVAL_TCP_NODELAY;
			sockvals.tcp_nodelay = 1;
		}
		tmpzval = php_stream_context_get_option(PHP_STREAM_CONTEXT(stream), "socket", "tcp_keepidle");
		if (tmpzval != NULL) {
			sockvals.mask |= PHP_SOCKVAL_TCP_KEEPIDLE;
			sockvals.keepalive.keepidle = (int)zval_get_long(tmpzval);
		}
	}

	php_socket_t clisock = php_network_accept_incoming_ex(sock->s.socket,
		xparam->want_textaddr ? &xparam->outputs.textaddr : NULL,
		xparam->want_addr ? &xparam->outputs.addr : NULL,
		xparam->want_addr ? &xparam->outputs.addrlen : NULL,
		xparam->inputs.timeout,
		xparam->want_errortext ? &xparam->outputs.error_text : NULL,
		&xparam->outputs.error_code,
		&sockvals);

	if (clisock != SOCK_ERR) {
		php_openssl_netstream_data_t *clisockdata = (php_openssl_netstream_data_t*) emalloc(sizeof(*clisockdata));

		/* copy underlying tcp fields */
		memset(clisockdata, 0, sizeof(*clisockdata));
		memcpy(clisockdata, sock, sizeof(clisockdata->s));

		clisockdata->s.socket = clisock;
#ifdef __linux__
		/* O_NONBLOCK is not inherited on Linux */
		clisockdata->s.is_blocked = true;
#endif

		xparam->outputs.client = php_stream_alloc_rel(stream->ops, clisockdata, NULL, "r+");
		if (xparam->outputs.client) {
			xparam->outputs.client->ctx = stream->ctx;
			if (stream->ctx) {
				GC_ADDREF(stream->ctx);
			}
		}

		if (xparam->outputs.client && sock->enable_on_connect) {
			/* remove the client bit */
			sock->method &= ~STREAM_CRYPTO_IS_CLIENT;

			clisockdata->method = sock->method;

			if (php_stream_xport_crypto_setup(xparam->outputs.client, clisockdata->method,
					sock->ctx ? stream : NULL) < 0 || php_stream_xport_crypto_enable(
					xparam->outputs.client, 1) < 0) {
				php_stream_warn(stream, ProtocolError, "Failed to enable crypto");

				php_stream_close(xparam->outputs.client);
				xparam->outputs.client = NULL;
				xparam->outputs.returncode = -1;
				if (xparam->want_errortext) {
					if (xparam->outputs.error_text) {
						zend_string_free(xparam->outputs.error_text);
					}
					xparam->outputs.error_text = ZSTR_INIT_LITERAL("Cannot enable crypto", 0);
				}
			}
		}
	}

	return xparam->outputs.client == NULL ? -1 : 0;
}
/* }}} */

static int php_openssl_sockop_set_option(php_stream *stream, int option, int value, void *ptrparam)  /* {{{ */
{
	php_openssl_netstream_data_t *sslsock = (php_openssl_netstream_data_t*)stream->abstract;
	php_stream_xport_crypto_param *cparam = (php_stream_xport_crypto_param *)ptrparam;
	php_stream_xport_param *xparam = (php_stream_xport_param *)ptrparam;

	switch (option) {
		case PHP_STREAM_OPTION_META_DATA_API:
			if (sslsock->ssl_active) {
				zval tmp;
				char *proto_str;
				const SSL_CIPHER *cipher;

				array_init(&tmp);

				switch (SSL_version(sslsock->ssl_handle)) {
#ifdef HAVE_TLS13
					case TLS1_3_VERSION: proto_str = "TLSv1.3"; break;
#endif
#ifdef HAVE_TLS12
					case TLS1_2_VERSION: proto_str = "TLSv1.2"; break;
#endif
#ifdef HAVE_TLS11
					case TLS1_1_VERSION: proto_str = "TLSv1.1"; break;
#endif
					case TLS1_VERSION: proto_str = "TLSv1"; break;
#ifdef HAVE_SSL3
					case SSL3_VERSION: proto_str = "SSLv3"; break;
#endif
					default: proto_str = "UNKNOWN";
				}

				cipher = SSL_get_current_cipher(sslsock->ssl_handle);

				add_assoc_string(&tmp, "protocol", proto_str);
				add_assoc_string(&tmp, "cipher_name", (char *) SSL_CIPHER_get_name(cipher));
				add_assoc_long(&tmp, "cipher_bits", SSL_CIPHER_get_bits(cipher, NULL));
				add_assoc_string(&tmp, "cipher_version", SSL_CIPHER_get_version(cipher));
				add_assoc_bool(&tmp, "session_reused", SSL_session_reused(sslsock->ssl_handle));

#ifdef HAVE_TLS13
				/* Report early data (0-RTT) outcome only when it was attempted */
				if (sslsock->early_data_state == PHP_OPENSSL_EARLY_DATA_DONE) {
					const char *early_data_status;
					switch (SSL_get_early_data_status(sslsock->ssl_handle)) {
						case SSL_EARLY_DATA_ACCEPTED:
							early_data_status = "accepted";
							break;
						case SSL_EARLY_DATA_REJECTED:
							early_data_status = "rejected";
							break;
						default:
							early_data_status = "not_sent";
							break;
					}
					add_assoc_string(&tmp, "early_data", early_data_status);
				}
#endif

#ifdef HAVE_TLS_ALPN
				{
					const unsigned char *alpn_proto = NULL;
					unsigned int alpn_proto_len = 0;

					SSL_get0_alpn_selected(sslsock->ssl_handle, &alpn_proto, &alpn_proto_len);
					if (alpn_proto) {
						add_assoc_stringl(&tmp, "alpn_protocol", (char *)alpn_proto, alpn_proto_len);
					}
				}
#endif
				add_assoc_zval((zval *)ptrparam, "crypto", &tmp);
			}

			add_assoc_bool((zval *)ptrparam, "timed_out", sslsock->s.timeout_event);
			add_assoc_bool((zval *)ptrparam, "blocked", sslsock->s.is_blocked);
			add_assoc_bool((zval *)ptrparam, "eof", stream->eof);

			return PHP_STREAM_OPTION_RETURN_OK;

		case PHP_STREAM_OPTION_CHECK_LIVENESS:
			{
				struct timeval tv;
				char buf;
				int alive = 1;

				if (value == -1) {
					if (sslsock->s.timeout.tv_sec == -1) {
#ifdef _WIN32
						tv.tv_sec = (long)PG(default_socket_timeout);
#else
						tv.tv_sec = (time_t)PG(default_socket_timeout);
#endif
						tv.tv_usec = 0;
					} else {
						tv = sslsock->connect_timeout;
					}
				} else {
					tv.tv_sec = value;
					tv.tv_usec = 0;
				}

				if (sslsock->s.socket == -1) {
					alive = 0;
				} else if (
					(
						!sslsock->ssl_active &&
						value == 0 &&
						!(stream->flags & PHP_STREAM_FLAG_NO_IO) &&
						((MSG_DONTWAIT != 0) || !sslsock->s.is_blocked)
					) ||
					php_pollfd_for(sslsock->s.socket, PHP_POLLREADABLE|POLLPRI, &tv) > 0
				) {
					/* the poll() call was skipped if the socket is non-blocking (or MSG_DONTWAIT is available) and if the timeout is zero */
					/* additionally, we don't use this optimization if SSL is active because in that case, we're not using MSG_DONTWAIT */
					if (sslsock->ssl_active) {
						int retry = 1;
						struct timeval start_time;
						struct timeval *timeout = NULL;
						bool began_blocked = sslsock->s.is_blocked;
						bool has_timeout = false;

						/* never use a timeout with non-blocking sockets */
						if (began_blocked) {
							timeout = &tv;
						}

						if (timeout) {
							php_openssl_set_blocking(sslsock, 0);
						}

						if (!sslsock->s.is_blocked && timeout && (timeout->tv_sec > 0 || (timeout->tv_sec == 0 && timeout->tv_usec))) {
							has_timeout = true;
							/* gettimeofday is not monotonic; using it here is not strictly correct */
							gettimeofday(&start_time, NULL);
						}

						/* Main IO loop. */
						do {
							struct timeval cur_time, elapsed_time, left_time;

							/* If we have a timeout to check, figure out how much time has elapsed since we started. */
							if (has_timeout) {
								gettimeofday(&cur_time, NULL);

								/* Determine how much time we've taken so far. */
								elapsed_time = php_openssl_subtract_timeval(cur_time, start_time);

								/* and return an error if we've taken too long. */
								if (php_openssl_compare_timeval(elapsed_time, *timeout) > 0 ) {
									/* If the socket was originally blocking, set it back. */
									if (began_blocked) {
										php_openssl_set_blocking(sslsock, 1);
									}
									sslsock->s.timeout_event = true;
									return PHP_STREAM_OPTION_RETURN_ERR;
								}
							}

							int n = SSL_peek(sslsock->ssl_handle, &buf, sizeof(buf));
							/* If we didn't do anything on the last loop (or an error) check to see if we should retry or exit. */
							if (n <= 0) {
								/* Now, do the IO operation. Don't block if we can't complete... */
								int err = SSL_get_error(sslsock->ssl_handle, n);
								switch (err) {
									case SSL_ERROR_SYSCALL:
										retry = php_socket_errno() == EAGAIN;
										break;
									case SSL_ERROR_WANT_READ:
									case SSL_ERROR_WANT_WRITE:
										retry = 1;
										break;
									default:
										/* any other problem is a fatal error */
										retry = 0;
								}

								/* Don't loop indefinitely in non-blocking mode if no data is available */
								if (!began_blocked || !has_timeout) {
									alive = retry;
									break;
								}

								/* Now, if we have to wait some time, and we're supposed to be blocking, wait for the socket to become
								* available. Now, php_pollfd_for uses select to wait up to our time_left value only...
								*/
								if (retry) {
									/* Now, how much time until we time out? */
									left_time = php_openssl_subtract_timeval(*timeout, elapsed_time);
									if (php_pollfd_for(sslsock->s.socket, PHP_POLLREADABLE|POLLPRI|POLLOUT, has_timeout ? &left_time : NULL) <= 0) {
										retry = 0;
										alive = 0;
									};
								}
							} else {
								retry = 0;
								alive = 1;
							}
							/* Finally, we keep going until there are any data or there is no time to wait. */
						} while (retry);

						if (began_blocked && !sslsock->s.is_blocked) {
							// Set it back to blocking
							php_openssl_set_blocking(sslsock, 1);
						}
					} else {
#ifdef PHP_WIN32
						int ret;
#else
						ssize_t ret;
#endif

						ret = recv(sslsock->s.socket, &buf, sizeof(buf), MSG_PEEK|MSG_DONTWAIT);
						if (0 == ret) {
							/* the counterpart did properly shutdown */
							alive = 0;
						} else if (0 > ret) {
							int err = php_socket_errno();
							if (err != EWOULDBLOCK && err != EMSGSIZE && err != EAGAIN) {
								/* there was an unrecoverable error */
								alive = 0;
							}
						}
					}
				}
				return alive ? PHP_STREAM_OPTION_RETURN_OK : PHP_STREAM_OPTION_RETURN_ERR;
			}

		case PHP_STREAM_OPTION_CRYPTO_API:

			switch(cparam->op) {

				case STREAM_XPORT_CRYPTO_OP_SETUP:
					cparam->outputs.returncode = php_openssl_setup_crypto(stream, sslsock, cparam);
					return PHP_STREAM_OPTION_RETURN_OK;
				case STREAM_XPORT_CRYPTO_OP_ENABLE:
					cparam->outputs.returncode = php_openssl_enable_crypto(stream, sslsock, cparam);
					return PHP_STREAM_OPTION_RETURN_OK;
				case STREAM_XPORT_CRYPTO_OP_GET_STATUS:
					cparam->outputs.returncode = sslsock->last_status;
					return PHP_STREAM_OPTION_RETURN_OK;
				default:
					/* fall through */
					break;
			}

			break;

		case PHP_STREAM_OPTION_XPORT_API:
			switch(xparam->op) {

				case STREAM_XPORT_OP_CONNECT:
				case STREAM_XPORT_OP_CONNECT_ASYNC:
					/* TODO: Async connects need to check the enable_on_connect option when
					 * we notice that the connect has actually been established */
					php_stream_socket_ops.set_option(stream, option, value, ptrparam);

					if ((sslsock->enable_on_connect) &&
						((xparam->outputs.returncode == 0) ||
						(xparam->op == STREAM_XPORT_OP_CONNECT_ASYNC &&
						xparam->outputs.returncode == 1 && xparam->outputs.error_code == EINPROGRESS)))
					{
						zval *val;
						php_stream *session_stream = NULL;

						if (GET_VER_OPT("session_stream")) {
							php_stream_from_zval_no_verify(session_stream, val);
						}

						if (php_stream_xport_crypto_setup(stream, sslsock->method, session_stream) < 0 ||
								php_stream_xport_crypto_enable(stream, 1) < 0) {
							php_stream_warn(stream, ProtocolError, "Failed to enable crypto");
							xparam->outputs.returncode = -1;
						}
					}
					return PHP_STREAM_OPTION_RETURN_OK;

				case STREAM_XPORT_OP_LISTEN:
					/* Do normal listen first */
					xparam->outputs.returncode = php_stream_socket_ops.set_option(
						stream, option, value, ptrparam);

					if (xparam->outputs.returncode == 0 && sslsock->enable_on_connect) {
						/* Create SSL_CTX early to share it for session resumption and early data */
						if (php_openssl_is_session_cache_enabled(stream, false)
#ifdef HAVE_TLS13
								|| php_openssl_is_server_early_data_enabled(stream)
#endif
						) {
							if (FAILURE == php_openssl_create_server_ctx(stream, sslsock, sslsock->method)) {
								xparam->outputs.returncode = -1;
							}
						}
					}
					return PHP_STREAM_OPTION_RETURN_OK;

				case STREAM_XPORT_OP_ACCEPT:
					/* we need to copy the additional fields that the underlying tcp transport
					 * doesn't know about */
					xparam->outputs.returncode = php_openssl_tcp_sockop_accept(stream, sslsock, xparam STREAMS_CC);


					return PHP_STREAM_OPTION_RETURN_OK;

				default:
					/* fall through */
					break;
			}
	}

	return php_stream_socket_ops.set_option(stream, option, value, ptrparam);
}
/* }}} */

static int php_openssl_sockop_cast(php_stream *stream, int castas, void **ret)  /* {{{ */
{
	php_openssl_netstream_data_t *sslsock = (php_openssl_netstream_data_t*)stream->abstract;

	switch(castas)	{
		case PHP_STREAM_AS_STDIO:
			if (sslsock->ssl_active) {
				return FAILURE;
			}
			if (ret)	{
				*ret = fdopen(sslsock->s.socket, stream->mode);
				if (*ret) {
					return SUCCESS;
				}
				return FAILURE;
			}
			return SUCCESS;

		case PHP_STREAM_AS_FD_FOR_SELECT:
			if (ret) {
				size_t pending;
				if (stream->writepos == stream->readpos
					&& sslsock->ssl_active
					&& (pending = (size_t)SSL_pending(sslsock->ssl_handle)) > 0) {
						php_stream_fill_read_buffer(stream, pending < stream->chunk_size
							? pending
							: stream->chunk_size);
				}

				*(php_socket_t *)ret = sslsock->s.socket;
			}
			return SUCCESS;

		case PHP_STREAM_AS_FD_FOR_POLL:
			/* Descriptor only, OpenSSL pending bytes stay put */
			if (ret) {
				*(php_socket_t *)ret = sslsock->s.socket;
			}
			return SUCCESS;

		case PHP_STREAM_AS_FD:
		case PHP_STREAM_AS_SOCKETD:
			if (sslsock->ssl_active) {
				return FAILURE;
			}
			if (ret) {
				*(php_socket_t *)ret = sslsock->s.socket;
			}
			return SUCCESS;
		case PHP_STREAM_AS_FD_FOR_COPY:
			if (sslsock->ssl_active) {
				return FAILURE;
			}
			if (ret) {
				php_io_fd *copy_fd = (php_io_fd *) ret;
				copy_fd->socket = sslsock->s.socket;
				copy_fd->fd_type = PHP_IO_FD_SOCKET;
				copy_fd->timeout = sslsock->s.timeout;
				copy_fd->is_blocked = sslsock->s.is_blocked;
			}
			return SUCCESS;
		default:
			return FAILURE;
	}
}
/* }}} */

static const php_stream_ops php_openssl_socket_ops = {
	php_openssl_sockop_write, php_openssl_sockop_read,
	php_openssl_sockop_close, php_openssl_sockop_flush,
	"tcp_socket/ssl",
	NULL, /* seek */
	php_openssl_sockop_cast,
	php_openssl_sockop_stat,
	php_openssl_sockop_set_option,
};

static zend_long php_openssl_get_crypto_method(
		php_stream_context *ctx, zend_long crypto_method)  /* {{{ */
{
	zval *val;

	if (ctx && (val = php_stream_context_get_option(ctx, "ssl", "crypto_method")) != NULL) {
		crypto_method = zval_get_long(val);
		crypto_method |= STREAM_CRYPTO_IS_CLIENT;
	}

	return crypto_method;
}
/* }}} */

static char *php_openssl_get_url_name(const char *resourcename,
		size_t resourcenamelen, int is_persistent, php_stream_context *context)  /* {{{ */
{
	if (!resourcename) {
		return NULL;
	}

	const php_uri_parser *uri_parser = php_stream_context_get_uri_parser("ssl", context);
	if (uri_parser == NULL) {
		zend_value_error("%s(): Provided stream context has invalid value for the \"uri_parser_class\" option", get_active_function_name());
		return NULL;
	}

	php_uri_internal *internal_uri = php_uri_parse(uri_parser, resourcename, resourcenamelen, true);
	if (internal_uri == NULL) {
		return NULL;
	}

	char * url_name = NULL;
	zval host_zv;
	zend_result result = php_uri_get_host(internal_uri, PHP_URI_COMPONENT_READ_MODE_RAW, &host_zv);
	if (result == SUCCESS && Z_TYPE(host_zv) == IS_STRING) {
		const char * host = Z_STRVAL(host_zv);
		size_t len = Z_STRLEN(host_zv);

		/* skip trailing dots */
		while (len && host[len-1] == '.') {
			--len;
		}

		if (len) {
			url_name = pestrndup(host, len, is_persistent);
		}
	}

	php_uri_free(internal_uri);
	zval_ptr_dtor(&host_zv);

	return url_name;
}
/* }}} */

php_stream *php_openssl_ssl_socket_factory(const char *proto, size_t protolen,
		const char *resourcename, size_t resourcenamelen,
		const char *persistent_id, int options, int flags,
		struct timeval *timeout,
		php_stream_context *context STREAMS_DC) /* {{{ */
{
	php_stream *stream = NULL;
	php_openssl_netstream_data_t *sslsock = NULL;

	sslsock = pemalloc(sizeof(php_openssl_netstream_data_t), persistent_id ? 1 : 0);
	memset(sslsock, 0, sizeof(*sslsock));

	sslsock->s.is_blocked = true;
	/* this timeout is used by standard stream funcs, therefore it should use the default value */
#ifdef _WIN32
	sslsock->s.timeout.tv_sec = (long)PG(default_socket_timeout);
#else
	sslsock->s.timeout.tv_sec = (time_t)PG(default_socket_timeout);
#endif
	sslsock->s.timeout.tv_usec = 0;

	/* use separate timeout for our private funcs */
	sslsock->connect_timeout.tv_sec = timeout->tv_sec;
	sslsock->connect_timeout.tv_usec = timeout->tv_usec;

	/* we don't know the socket until we have determined if we are binding or
	 * connecting */
	sslsock->s.socket = -1;

	/* Initialize context as NULL */
	sslsock->ctx = NULL;

	stream = php_stream_alloc_rel(&php_openssl_socket_ops, sslsock, persistent_id, "r+");

	if (stream == NULL)	{
		pefree(sslsock, persistent_id ? 1 : 0);
		return NULL;
	}

	if (strncmp(proto, "ssl", protolen) == 0) {
		sslsock->enable_on_connect = 1;
		sslsock->method = php_openssl_get_crypto_method(context, STREAM_CRYPTO_METHOD_TLS_ANY_CLIENT);
	} else if (strncmp(proto, "sslv2", protolen) == 0) {
		php_stream_warn(stream, ProtocolUnsupported, "SSLv2 unavailable in this PHP version");
		php_stream_close(stream);
		return NULL;
	} else if (strncmp(proto, "sslv3", protolen) == 0) {
#ifdef HAVE_SSL3
		sslsock->enable_on_connect = 1;
		sslsock->method = STREAM_CRYPTO_METHOD_SSLv3_CLIENT;
#else
		php_stream_warn(stream, ProtocolUnsupported,
			"SSLv3 support is not compiled into the OpenSSL library against which PHP is linked");
		php_stream_close(stream);
		return NULL;
#endif
	} else if (strncmp(proto, "tls", protolen) == 0) {
		sslsock->enable_on_connect = 1;
		sslsock->method = php_openssl_get_crypto_method(context, STREAM_CRYPTO_METHOD_TLS_ANY_CLIENT);
	} else if (strncmp(proto, "tlsv1.0", protolen) == 0) {
		sslsock->enable_on_connect = 1;
		sslsock->method = STREAM_CRYPTO_METHOD_TLSv1_0_CLIENT;
	} else if (strncmp(proto, "tlsv1.1", protolen) == 0) {
#ifdef HAVE_TLS11
		sslsock->enable_on_connect = 1;
		sslsock->method = STREAM_CRYPTO_METHOD_TLSv1_1_CLIENT;
#else
		php_stream_warn(stream, ProtocolUnsupported,
			"TLSv1.1 support is not compiled into the OpenSSL library against which PHP is linked");
		php_stream_close(stream);
		return NULL;
#endif
	} else if (strncmp(proto, "tlsv1.2", protolen) == 0) {
#ifdef HAVE_TLS12
		sslsock->enable_on_connect = 1;
		sslsock->method = STREAM_CRYPTO_METHOD_TLSv1_2_CLIENT;
#else
		php_stream_warn(stream, ProtocolUnsupported,
			"TLSv1.2 support is not compiled into the OpenSSL library against which PHP is linked");
		php_stream_close(stream);
		return NULL;
#endif
	} else if (strncmp(proto, "tlsv1.3", protolen) == 0) {
#ifdef HAVE_TLS13
		sslsock->enable_on_connect = 1;
		sslsock->method = STREAM_CRYPTO_METHOD_TLSv1_3_CLIENT;
#else
		php_stream_warn(stream, ProtocolUnsupported,
			"TLSv1.3 support is not compiled into the OpenSSL library against which PHP is linked");
		php_stream_close(stream);
		return NULL;
#endif
	}

	sslsock->url_name = php_openssl_get_url_name(resourcename, resourcenamelen, !!persistent_id, context);

	return stream;
}
/* }}} */
