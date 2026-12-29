--TEST--
tls:// the retry of a write that stays in the send queue cannot be shorter
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!function_exists('proc_open')) die('skip proc_open() not available');
?>
--FILE--
<?php
$certFile = __DIR__ . DIRECTORY_SEPARATOR . 'tls_write_retry_shorter.pem.tmp';
include 'CertificateGenerator.inc';
(new CertificateGenerator())->saveNewCertAsFileWithKey('tls-server', $certFile);

$serverCode = <<<'CODE'
    $ctx = stream_context_create(['ssl' => ['local_cert' => '%s']]);
    $server = stream_socket_server('tlsv1.2://127.0.0.1:0', $errno, $errstr,
        STREAM_SERVER_BIND | STREAM_SERVER_LISTEN, $ctx);
    phpt_notify_server_start($server);

    $peer = stream_socket_accept($server, 10);
    stream_set_timeout($peer, 10);
    phpt_wait(); // until a write of the client is stuck

    $data = '';
    while (($read = @fread($peer, 65536)) !== false && $read !== '') {
        $data .= $read;
    }
    fclose($peer);
    phpt_notify(message: strlen($data) . (trim($data, 'A') === '' ? ' of A' : ' with other data'));
CODE;
$serverCode = sprintf($serverCode, $certFile);

$clientCode = <<<'CODE'
    $ctx = stream_context_create(['ssl' => ['verify_peer' => false, 'verify_peer_name' => false]]);
    $client = stream_socket_client('tlsv1.2://{{ ADDR }}', $errno, $errstr, 10, STREAM_CLIENT_CONNECT, $ctx);
    stream_set_blocking($client, false);

    $block = str_repeat('A', 8192);
    $accepted = 0;
    while (($written = fwrite($client, $block)) === strlen($block)) {
        $accepted += $written;
    }
    var_dump($written);
    // The refused block is in the queue: other, shorter data cannot take its place
    var_dump(fwrite($client, str_repeat('B', 100)));

    phpt_notify();
    stream_set_blocking($client, true);
    stream_set_timeout($client, 10);
    var_dump(fwrite($client, $block));
    $accepted += strlen($block);
    fclose($client);
    var_dump(trim(phpt_wait()) === $accepted . ' of A');
CODE;

include 'ServerClientTestCase.inc';
ServerClientTestCase::getInstance()->run($clientCode, $serverCode);
?>
--CLEAN--
<?php
@unlink(__DIR__ . DIRECTORY_SEPARATOR . 'tls_write_retry_shorter.pem.tmp');
?>
--EXPECTF--
int(0)

Warning: fwrite(): SSL: the retry of a write is shorter than the write in %s on line %d
bool(false)
int(8192)
bool(true)
