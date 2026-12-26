--TEST--
GH-26550 (No warning when OpenSSL rejects the "ciphers" SSL context option)
--EXTENSIONS--
openssl
--FILE--
<?php
$server = stream_socket_server('tcp://127.0.0.1:0', $errno, $errstr);
$address = stream_socket_get_name($server, false);

$context = stream_context_create(['ssl' => ['ciphers' => 'bogus', 'verify_peer' => false]]);
$client = stream_socket_client("tcp://$address", $errno, $errstr, 1, STREAM_CLIENT_CONNECT, $context);
var_dump(stream_socket_enable_crypto($client, true, STREAM_CRYPTO_METHOD_TLS_CLIENT));
fclose($client);
?>
--EXPECTF--
Warning: stream_socket_enable_crypto(): Failed setting cipher list `bogus' in %s on line %d
bool(false)
