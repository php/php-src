--TEST--
timed_out in stream_get_meta_data() describes the last read in SSL stream wrapper
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!function_exists("proc_open")) die("skip no proc_open");
?>
--FILE--
<?php
$certFile = __DIR__ . DIRECTORY_SEPARATOR . 'stream_meta_data_timed_out.pem.tmp';

$serverCode = <<<'CODE'
    $ctx = stream_context_create(['ssl' => ['local_cert' => '%s']]);
    $flags = STREAM_SERVER_BIND|STREAM_SERVER_LISTEN;
    $server = stream_socket_server("tls://127.0.0.1:0", $errno, $errstr, $flags, $ctx);
    phpt_notify_server_start($server);

    $conn = stream_socket_accept($server, 30);

    phpt_wait();
    fwrite($conn, "hello\n");

    phpt_wait();
    fclose($conn);
CODE;
$serverCode = sprintf($serverCode, $certFile);

$clientCode = <<<'CODE'
    $ctx = stream_context_create(['ssl' => [
        'verify_peer' => false,
        'verify_peer_name' => false,
    ]]);

    $client = stream_socket_client("tls://{{ ADDR }}", $errno, $errstr, 30, STREAM_CLIENT_CONNECT, $ctx);
    stream_set_timeout($client, 1);

    var_dump(fgets($client));
    var_dump(stream_get_meta_data($client)['timed_out']);

    phpt_notify();
    $read = [$client];
    $write = $except = null;
    stream_select($read, $write, $except, 30);

    var_dump(fgets($client));
    var_dump(stream_get_meta_data($client)['timed_out']);

    var_dump(fgets($client));
    var_dump(stream_get_meta_data($client)['timed_out']);

    phpt_notify();
    $read = [$client];
    $write = $except = null;
    stream_select($read, $write, $except, 30);

    var_dump(fgets($client));
    var_dump(stream_get_meta_data($client)['timed_out']);
CODE;

include 'CertificateGenerator.inc';
$certificateGenerator = new CertificateGenerator();
$certificateGenerator->saveNewCertAsFileWithKey('stream_meta_data_timed_out', $certFile);

include dirname(__DIR__, 2) . '/standard/tests/ServerClientTestCase.inc';
ServerClientTestCase::getInstance()->run($clientCode, $serverCode);
?>
--CLEAN--
<?php
@unlink(__DIR__ . DIRECTORY_SEPARATOR . 'stream_meta_data_timed_out.pem.tmp');
?>
--EXPECT--
bool(false)
bool(true)
string(6) "hello
"
bool(false)
bool(false)
bool(true)
bool(false)
bool(false)
