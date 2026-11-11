--TEST--
tls:// writes to a peer that does not read are neither duplicated nor lost
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!function_exists('proc_open')) die('skip proc_open() not available');
?>
--FILE--
<?php
$certFile = __DIR__ . DIRECTORY_SEPARATOR . 'tls_write_peer_not_reading.pem.tmp';
include 'CertificateGenerator.inc';
(new CertificateGenerator())->saveNewCertAsFileWithKey('tls-server', $certFile);

$serverCode = <<<'CODE'
    $ctx = stream_context_create(['ssl' => ['local_cert' => '%s']]);
    // TLS 1.2: the session tickets of TLS 1.3 would stay unread in the client, and its close
    // would reset the connection
    $server = stream_socket_server('tlsv1.2://127.0.0.1:0', $errno, $errstr,
        STREAM_SERVER_BIND | STREAM_SERVER_LISTEN, $ctx);
    phpt_notify_server_start($server);

    for ($i = 0; $i < 2; $i++) {
        $peer = stream_socket_accept($server, 10);
        stream_set_timeout($peer, 10);
        phpt_wait(); // until the writes of the client are stuck

        $data = '';
        while (($read = @fread($peer, 65536)) !== false && $read !== '') {
            $data .= $read;
        }
        fclose($peer);

        $accepted = (int) phpt_wait();
        $expected = '';
        for ($block = 0; strlen($expected) < strlen($data); $block++) {
            $expected .= str_repeat(sprintf('%%08d', $block), 2048);
        }
        $inOrder = $data === substr($expected, 0, strlen($data));
        phpt_notify(message: ($inOrder ? 'in order' : 'corrupted') . ', '
            . (strlen($data) >= $accepted ? 'complete' : 'lost ' . ($accepted - strlen($data))));
    }
CODE;
$serverCode = sprintf($serverCode, $certFile);

$clientCode = <<<'CODE'
    $connect = fn() => stream_socket_client('tlsv1.2://{{ ADDR }}', $errno, $errstr, 10, STREAM_CLIENT_CONNECT,
        stream_context_create(['ssl' => ['verify_peer' => false, 'verify_peer_name' => false]]));
    $block = fn(int $n) => str_repeat(sprintf('%08d', $n), 2048);

    // Blocking: a write that timed out is retried
    $client = $connect();
    stream_set_timeout($client, 0, 100000);
    $accepted = $failed = 0;
    for ($i = 0, $last = PHP_INT_MAX; $i < $last; $i++) {
        for ($data = $block($i); $data !== ''; $data = substr($data, $written)) {
            $written = (int) @fwrite($client, $data);
            $accepted += $written;
            if ($written === 0 && ++$failed === 3) {
                phpt_notify();
                stream_set_timeout($client, 10);
                $last = $i + 10;
            }
        }
    }
    fclose($client);
    phpt_notify(message: (string) $accepted);
    echo 'retried write: ', phpt_wait();

    // Non-blocking: closed when nothing more is accepted
    $client = $connect();
    stream_set_blocking($client, false);
    $accepted = $failed = 0;
    for ($i = 0; $failed < 20; $i++) {
        for ($data = $block($i); $data !== '' && $failed < 20; $data = substr($data, $written)) {
            $written = (int) @fwrite($client, $data);
            $accepted += $written;
            $failed = $written === 0 ? $failed + 1 : 0;
            if ($written === 0) {
                usleep(5000);
            }
        }
    }
    fclose($client);
    phpt_notify();
    phpt_notify(message: (string) $accepted);
    echo 'close: ', phpt_wait();
CODE;

include 'ServerClientTestCase.inc';
ServerClientTestCase::getInstance()->run($clientCode, $serverCode);
?>
--CLEAN--
<?php
@unlink(__DIR__ . DIRECTORY_SEPARATOR . 'tls_write_peer_not_reading.pem.tmp');
?>
--EXPECT--
retried write: in order, complete
close: in order, complete
