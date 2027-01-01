--TEST--
tls stream wrapper when TLS 1.3 not available
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!function_exists("proc_open")) die("skip no proc_open");
if (@stream_socket_server('tlsv1.3://127.0.0.1:0')) die("skip TLS 1.3 available");
?>
--FILE--
<?php
$certFile = __DIR__ . DIRECTORY_SEPARATOR . 'tls_wrapper_without_tls_v1.3.pem.tmp';

$serverCode = <<<'CODE'
    $flags = STREAM_SERVER_BIND|STREAM_SERVER_LISTEN;
    $ctx = stream_context_create(['ssl' => [
        'local_cert' => '%s',
    ]]);

    $server = stream_socket_server('tls://127.0.0.1:0', $errno, $errstr, $flags, $ctx);
    phpt_notify_server_start($server);

    for ($i = 0; $i < 3; $i++) {
        @stream_socket_accept($server, 3);
    }
CODE;
$serverCode = sprintf($serverCode, $certFile);

$clientCode = <<<'CODE'
    $flags = STREAM_CLIENT_CONNECT;
    $ctx = stream_context_create(['ssl' => [
        'verify_peer' => false,
        'verify_peer_name' => false,
        'crypto_method' => STREAM_CRYPTO_METHOD_TLSv1_3_CLIENT,
    ]]);

    $client = stream_socket_client("tls://{{ ADDR }}", $errno, $errstr, 3, $flags, $ctx);
    var_dump($client);

    $ctx = stream_context_create(['ssl' => [
        'verify_peer' => false,
        'verify_peer_name' => false,
        'min_proto_version' => STREAM_CRYPTO_PROTO_TLSv1_3,
    ]]);

    $client = stream_socket_client("tls://{{ ADDR }}", $errno, $errstr, 3, $flags, $ctx);
    var_dump($client);

    $ctx = stream_context_create(['ssl' => [
        'verify_peer' => false,
        'verify_peer_name' => false,
    ]]);

    $client = stream_socket_client("tcp://{{ ADDR }}", $errno, $errstr, 3, $flags, $ctx);
    var_dump(stream_socket_enable_crypto($client, true, STREAM_CRYPTO_METHOD_TLSv1_3_CLIENT));
    var_dump(stream_socket_enable_crypto($client, true, STREAM_CRYPTO_METHOD_TLS_CLIENT));
    var_dump(stream_get_meta_data($client)['crypto']['protocol']);

    $ctx = stream_context_create(['ssl' => [
        'local_cert' => '%s',
        'crypto_method' => STREAM_CRYPTO_METHOD_TLSv1_3_SERVER,
    ]]);

    $server = stream_socket_server('tls://127.0.0.1:0', $errno, $errstr, STREAM_SERVER_BIND|STREAM_SERVER_LISTEN, $ctx);
    $client = stream_socket_client('tcp://' . stream_socket_get_name($server, false), $errno, $errstr, 3, $flags);
    fclose($client);
    var_dump(stream_socket_accept($server, 3));
CODE;
$clientCode = sprintf($clientCode, $certFile);

include 'CertificateGenerator.inc';
$certificateGenerator = new CertificateGenerator();
$certificateGenerator->saveNewCertAsFileWithKey('tls_wrapper_without_tls_v1.3', $certFile);

include dirname(__DIR__, 2) . '/standard/tests/ServerClientTestCase.inc';
ServerClientTestCase::getInstance()->run($clientCode, $serverCode);
?>
--CLEAN--
<?php
@unlink(__DIR__ . DIRECTORY_SEPARATOR . 'tls_wrapper_without_tls_v1.3.pem.tmp');
?>
--EXPECTF--
Warning: stream_socket_client(): TLSv1.3 support is not compiled into the OpenSSL library against which PHP is linked in %s on line %d

Warning: stream_socket_client(): Failed to enable crypto in %s on line %d

Warning: stream_socket_client(): Unable to connect to tls://127.0.0.1:%d (Unknown error) in %s on line %d
bool(false)

Warning: stream_socket_client(): TLSv1.3 support is not compiled into the OpenSSL library against which PHP is linked in %s on line %d

Warning: stream_socket_client(): Failed to enable crypto in %s on line %d

Warning: stream_socket_client(): Unable to connect to tls://127.0.0.1:%d (Unknown error) in %s on line %d
bool(false)

Warning: stream_socket_enable_crypto(): TLSv1.3 support is not compiled into the OpenSSL library against which PHP is linked in %s on line %d
bool(false)
bool(true)
string(7) "TLSv1.2"

Warning: stream_socket_accept(): TLSv1.3 support is not compiled into the OpenSSL library against which PHP is linked in %s on line %d

Warning: stream_socket_accept(): Failed to enable crypto in %s on line %d

Warning: stream_socket_accept(): Accept failed: Cannot enable crypto in %s on line %d
bool(false)
