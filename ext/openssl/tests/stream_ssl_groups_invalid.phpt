--TEST--
ssl stream context "groups" option: invalid group list emits a warning
--EXTENSIONS--
openssl
--FILE--
<?php
$server = stream_socket_server('tcp://127.0.0.1:0', $errno, $errstr);
$address = stream_socket_get_name($server, false);

function try_groups($groups): void {
    global $address;

    $context = stream_context_create([
        'ssl' => ['groups' => $groups],
    ]);
    $client = stream_socket_client("tcp://$address", $errno, $errstr, 1, STREAM_CLIENT_CONNECT, $context);
    var_dump(stream_socket_enable_crypto($client, true, STREAM_CRYPTO_METHOD_TLS_CLIENT));
    fclose($client);
}

foreach (['', 'not-a-real-group', 'X25519:not-a-real-group'] as $groups) {
    try_groups($groups);
}
?>
--EXPECTF--
Warning: stream_socket_enable_crypto(): Failed setting TLS groups, the group list must not be empty in %s on line %d
bool(false)

Warning: stream_socket_enable_crypto(): Failed setting TLS groups "not-a-real-group"%A in %s on line %d
bool(false)

Warning: stream_socket_enable_crypto(): Failed setting TLS groups "X25519:not-a-real-group"%A in %s on line %d
bool(false)
