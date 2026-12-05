--TEST--
ssl stream context "groups" option: the handshake succeeds only with a common key exchange group
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!function_exists("proc_open")) die("skip no proc_open");
?>
--FILE--
<?php
$certFile = __DIR__ . DIRECTORY_SEPARATOR . 'stream_ssl_groups.pem.tmp';

$serverCode = <<<'CODE'
    $serverUri = "ssl://127.0.0.1:0";
    $serverFlags = STREAM_SERVER_BIND | STREAM_SERVER_LISTEN;
    $serverCtx = stream_context_create(['ssl' => [
        'local_cert' => '%s',
        'groups' => 'X25519',
    ]]);

    $server = stream_socket_server($serverUri, $errno, $errstr, $serverFlags, $serverCtx);
    phpt_notify_server_start($server);

    @stream_socket_accept($server, 5);
    @stream_socket_accept($server, 5);
CODE;
$serverCode = sprintf($serverCode, $certFile);

$clientCode = <<<'CODE'
    $serverUri = "ssl://{{ ADDR }}";
    $clientFlags = STREAM_CLIENT_CONNECT;
    $matchingCtx = stream_context_create(['ssl' => [
        'groups' => 'secp384r1:X25519',
        'verify_peer' => false,
        'verify_peer_name' => false,
    ]]);
    $client = stream_socket_client($serverUri, $errno, $errstr, 5, $clientFlags, $matchingCtx);
    var_dump($client !== false);

    $mismatchingCtx = stream_context_create(['ssl' => [
        // No group in common with the server's "X25519" list.
        'groups' => 'secp384r1',
        'verify_peer' => false,
        'verify_peer_name' => false,
    ]]);
    $client = stream_socket_client($serverUri, $errno, $errstr, 5, $clientFlags, $mismatchingCtx);
    var_dump($client);
CODE;

include 'CertificateGenerator.inc';
$certificateGenerator = new CertificateGenerator();
$certificateGenerator->saveNewCertAsFileWithKey('stream_ssl_groups', $certFile);

include 'ServerClientTestCase.inc';
ServerClientTestCase::getInstance()->run($clientCode, $serverCode);
?>
--CLEAN--
<?php
@unlink(__DIR__ . DIRECTORY_SEPARATOR . 'stream_ssl_groups.pem.tmp');
?>
--EXPECTF--
bool(true)

Warning: stream_socket_client(): SSL operation failed with code 1. OpenSSL Error messages:
error:%s:SSL routines:%S:%s alert handshake failure in %s : eval()'d code on line %d

Warning: stream_socket_client(): Failed to enable crypto in %s : eval()'d code on line %d

Warning: stream_socket_client(): Unable to connect to ssl://127.0.0.1:%d (Unknown error) in %s : eval()'d code on line %d
bool(false)
