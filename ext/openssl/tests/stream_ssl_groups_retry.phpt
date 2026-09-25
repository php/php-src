--TEST--
ssl stream context "groups" option: retrying after an invalid group list does not leak
--EXTENSIONS--
openssl
--FILE--
<?php
$server = stream_socket_server('tcp://127.0.0.1:0');
$ctx = stream_context_create(['ssl' => ['groups' => 'bogus']]);
$client = stream_socket_client('tcp://' . stream_socket_get_name($server, false), context: $ctx);

var_dump(@stream_socket_enable_crypto($client, true, STREAM_CRYPTO_METHOD_TLS_CLIENT));
var_dump(@stream_socket_enable_crypto($client, true, STREAM_CRYPTO_METHOD_TLS_CLIENT));
?>
--EXPECT--
bool(false)
bool(false)
