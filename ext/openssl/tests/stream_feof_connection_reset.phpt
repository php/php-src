--TEST--
TLS feof(): a connection reset by the peer is not a warning
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!function_exists('proc_open')) die('skip proc_open() not available');
if (PHP_OS_FAMILY === 'Windows') die('skip the shell of the test is a POSIX one');
if (!in_array('tlsv1.3', stream_get_transports())) die('skip TLS 1.3 not available');
?>
--FILE--
<?php
$certFile = __DIR__ . DIRECTORY_SEPARATOR . 'stream_feof_connection_reset.pem.tmp';
include 'CertificateGenerator.inc';
(new CertificateGenerator())->saveNewCertAsFileWithKey('feof-reset', $certFile);

$ctx = stream_context_create(['ssl' => ['local_cert' => $certFile]]);
$server = stream_socket_server('tlsv1.3://127.0.0.1:0', $errno, $errstr,
    STREAM_SERVER_BIND | STREAM_SERVER_LISTEN, $ctx);
$addr = stream_socket_get_name($server, false);

/* The client connects and never reads: killed with data of the server unread, the system resets
 * the connection and no close_notify is sent */
$clientCode = <<<'CODE'
$ctx = stream_context_create(['ssl' => ['verify_peer' => false, 'verify_peer_name' => false]]);
$client = stream_socket_client('tlsv1.3://%s', $errno, $errstr, 10, STREAM_CLIENT_CONNECT, $ctx);
echo "ready\n";
sleep(30);
CODE;
/* exec: the shell is replaced by the client, so that the kill reaches it */
$cmd = sprintf('exec %s %s -r %s', PHP_BINARY, getenv('TEST_PHP_EXTRA_ARGS') ?: '',
    escapeshellarg(sprintf($clientCode, $addr)));
$proc = proc_open($cmd, [1 => ['pipe', 'w']], $pipes);

$peer = stream_socket_accept($server, 10);
var_dump(fgets($pipes[1]));
fwrite($peer, 'unread');
usleep(300000);
proc_terminate($proc, 9);
proc_close($proc);
usleep(300000);

$warnings = [];
set_error_handler(function ($no, $message) use (&$warnings) {
    $warnings[] = $message;
    return true;
});
/* The client is gone: the answer is yes, and it is no business of feof() to complain */
var_dump(feof($peer));
restore_error_handler();
var_dump($warnings);
?>
--CLEAN--
<?php
@unlink(__DIR__ . DIRECTORY_SEPARATOR . 'stream_feof_connection_reset.pem.tmp');
?>
--EXPECT--
string(6) "ready
"
bool(true)
array(0) {
}
