--TEST--
Retrying stream_socket_enable_crypto() after a failed crypto setup does not leak
--EXTENSIONS--
openssl
--FILE--
<?php
function enable_twice(bool $isClient, array $options): void
{
    $server = stream_socket_server('tcp://127.0.0.1:0', context: stream_context_create());
    $client = stream_socket_client('tcp://' . stream_socket_get_name($server, false),
        context: stream_context_create());
    $stream = $isClient ? $client : stream_socket_accept($server);
    stream_set_blocking($stream, false);
    stream_context_set_options($stream, ['ssl' => $options]);

    $method = $isClient ? STREAM_CRYPTO_METHOD_TLS_CLIENT : STREAM_CRYPTO_METHOD_TLS_SERVER;
    var_dump(@stream_socket_enable_crypto($stream, true, $method));
    var_dump(@stream_socket_enable_crypto($stream, true, $method));
}

echo "cafile\n";
enable_twice(true, ['cafile' => __DIR__ . '/does-not-exist.pem']);

echo "ciphers\n";
enable_twice(true, ['ciphers' => 'bogus']);

echo "local_cert\n";
enable_twice(true, ['local_cert' => __DIR__ . '/does-not-exist.pem']);

echo "alpn_protocols with dh_param\n";
enable_twice(false, ['alpn_protocols' => 'h2', 'dh_param' => __DIR__ . '/does-not-exist.pem']);

echo "SNI_server_certs\n";
enable_twice(false, ['SNI_server_certs' => [
    'cs.php.net' => __DIR__ . '/sni_server_cs_expired.pem',
    'uk.php.net' => 1,
]]);
?>
--EXPECT--
cafile
bool(false)
bool(false)
ciphers
bool(false)
bool(false)
local_cert
bool(false)
bool(false)
alpn_protocols with dh_param
bool(false)
bool(false)
SNI_server_certs
bool(false)
bool(false)
