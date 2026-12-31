--TEST--
PKCS#11 URI: not supported by OpenSSL older than 3.0
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (OPENSSL_VERSION_NUMBER >= 0x30000000) die('skip only for OpenSSL older than 3.0');
?>
--FILE--
<?php
/* Copyright Vincent Jardin 2026 vjardin@free.fr */

$uri = 'pkcs11:object=key?pin-value=1234';

var_dump(openssl_pkey_get_private($uri));
var_dump(openssl_pkey_get_public($uri));
var_dump(openssl_x509_read($uri));

$server = stream_socket_server('tcp://127.0.0.1:0');
$client = stream_socket_client(
    'tcp://' . stream_socket_get_name($server, false),
    context: stream_context_create(['ssl' => ['local_cert' => $uri]])
);
var_dump(stream_socket_enable_crypto($client, true, STREAM_CRYPTO_METHOD_TLS_CLIENT));
?>
--EXPECTF--
Warning: openssl_pkey_get_private(): PKCS#11 URIs require OpenSSL 3.0 or later in %s on line %d
bool(false)

Warning: openssl_pkey_get_public(): PKCS#11 URIs require OpenSSL 3.0 or later in %s on line %d
bool(false)

Warning: openssl_x509_read(): PKCS#11 URIs require OpenSSL 3.0 or later in %s on line %d

Warning: openssl_x509_read(): X.509 Certificate cannot be retrieved in %s on line %d
bool(false)

Warning: stream_socket_enable_crypto(): PKCS#11 URIs require OpenSSL 3.0 or later in %s on line %d

Warning: stream_socket_enable_crypto(): Unable to set local cert from PKCS#11 URI in %s on line %d
bool(false)
