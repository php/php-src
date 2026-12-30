--TEST--
TLS PSK callback exceptions propagate unchanged in stream exception error mode
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!function_exists("proc_open")) die("skip no proc_open");
if (str_contains(OPENSSL_VERSION_TEXT, 'LibreSSL')) die("skip LibreSSL does not support PSK");
?>
--FILE--
<?php
$serverThrows = <<<'CODE'
    $ctx = stream_context_create(['ssl' => [
        'crypto_method' => %1$s,
        'ciphers' => 'PSK',
        'psk_server_cb' => function ($stream, string $identity): ?Openssl\Psk {
            throw new RuntimeException('server callback boom');
        },
    ], 'stream' => ['error_mode' => StreamErrorMode::%2$s]]);
    $server = stream_socket_server('tls://127.0.0.1:0', $errno, $errstr,
        STREAM_SERVER_BIND | STREAM_SERVER_LISTEN, $ctx);
    phpt_notify_server_start($server);
    try {
        @stream_socket_accept($server, 30);
        $result = "no exception";
    } catch (Throwable $e) {
        $result = $e::class . ": " . $e->getMessage() . ", previous: " . get_debug_type($e->getPrevious());
    }
    phpt_notify(message: $result);
CODE;

$serverClient = <<<'CODE'
    $ctx = stream_context_create(['ssl' => [
        'crypto_method' => %1$s,
        'ciphers' => 'PSK',
        'verify_peer' => false,
        'verify_peer_name' => false,
        'psk_client_cb' => function ($stream): ?Openssl\Psk {
            return new Openssl\Psk(str_repeat("\x42", 32), 'id');
        },
    ]]);
    @stream_socket_client('tls://{{ ADDR }}', $errno, $errstr, 30, STREAM_CLIENT_CONNECT, $ctx);
    echo "Server: ", trim(phpt_wait()), "\n";
CODE;

$clientServer = <<<'CODE'
    $ctx = stream_context_create(['ssl' => [
        'crypto_method' => %1$s,
        'ciphers' => 'PSK',
        'psk_server_cb' => function ($stream, string $identity): ?Openssl\Psk {
            return new Openssl\Psk(str_repeat("\x42", 32));
        },
    ]]);
    $server = stream_socket_server('tls://127.0.0.1:0', $errno, $errstr,
        STREAM_SERVER_BIND | STREAM_SERVER_LISTEN, $ctx);
    phpt_notify_server_start($server);
    @stream_socket_accept($server, 30);
CODE;

$clientThrows = <<<'CODE'
    $ctx = stream_context_create(['ssl' => [
        'crypto_method' => %1$s,
        'ciphers' => 'PSK',
        'verify_peer' => false,
        'verify_peer_name' => false,
        'psk_client_cb' => function ($stream): ?Openssl\Psk {
            throw new RuntimeException('client callback boom');
        },
    ], 'stream' => ['error_mode' => StreamErrorMode::%2$s]]);
    try {
        @stream_socket_client('tls://{{ ADDR }}', $errno, $errstr, 30, STREAM_CLIENT_CONNECT, $ctx);
        echo "Client: no exception\n";
    } catch (Throwable $e) {
        echo "Client: ", $e::class, ": ", $e->getMessage(), ", previous: ", get_debug_type($e->getPrevious()), "\n";
    }
CODE;

include __DIR__ . '/ServerClientTestCase.inc';
foreach (['TLSv1_2', 'TLSv1_3'] as $version) {
    foreach (['Error', 'Exception'] as $mode) {
        echo "$version $mode:\n";
        ServerClientTestCase::getInstance()->run(
            sprintf($serverClient, "STREAM_CRYPTO_METHOD_{$version}_CLIENT"),
            sprintf($serverThrows, "STREAM_CRYPTO_METHOD_{$version}_SERVER", $mode)
        );
        ServerClientTestCase::getInstance()->run(
            sprintf($clientThrows, "STREAM_CRYPTO_METHOD_{$version}_CLIENT", $mode),
            sprintf($clientServer, "STREAM_CRYPTO_METHOD_{$version}_SERVER")
        );
    }
}
?>
--EXPECT--
TLSv1_2 Error:
Server: RuntimeException: server callback boom, previous: null
Client: RuntimeException: client callback boom, previous: null
TLSv1_2 Exception:
Server: RuntimeException: server callback boom, previous: null
Client: RuntimeException: client callback boom, previous: null
TLSv1_3 Error:
Server: RuntimeException: server callback boom, previous: null
Client: RuntimeException: client callback boom, previous: null
TLSv1_3 Exception:
Server: RuntimeException: server callback boom, previous: null
Client: RuntimeException: client callback boom, previous: null
