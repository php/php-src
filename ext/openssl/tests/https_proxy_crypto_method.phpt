--TEST--
HTTPS through a proxy uses the crypto_method SSL context option
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!function_exists("proc_open")) die("skip no proc_open");
if (!@stream_socket_server('tlsv1.3://127.0.0.1:0')) die("skip TLS 1.3 not available");
if (substr(PHP_OS, 0, 3) == 'WIN') {
    die("skip not reliable on Windows due to proxy wait limitation");
}
?>
--FILE--
<?php

include 'CertificateGenerator.inc';
$certificateGenerator = new CertificateGenerator();
$caFile = __DIR__ . '/https_proxy_crypto_method_ca.pem.tmp';
$certFile = __DIR__ . '/https_proxy_crypto_method.pem.tmp';
$certificateGenerator->saveCaCert($caFile);
$certificateGenerator->saveNewCertAsFileWithKey('www.php.net', $certFile);

$serverCode = <<<'CODE'
    $serverFlags = STREAM_SERVER_BIND | STREAM_SERVER_LISTEN;
    $ctx = stream_context_create(['ssl' => ['local_cert' => '%s']]);

    $server = stream_socket_server('tls://127.0.0.1:0', $errno, $errstr, $serverFlags, $ctx);
    phpt_notify_server_start($server);

    for ($i=0; $i < 3; $i++) {
        $conn = stream_socket_accept($server, 3);

        // reading request headers
        while (($line = fgets($conn)) !== false) {
            if (rtrim($line) === '') break; // empty line means end of headers
        }

        fwrite($conn, "HTTP/1.0 200 OK\r\n\r\nHello from server $i");
        fclose($conn);
    }

    phpt_wait();
CODE;
$serverCode = sprintf($serverCode, $certFile);

$proxyCode = <<<'CODE'
    $flags = STREAM_SERVER_BIND | STREAM_SERVER_LISTEN;
    $server = stream_socket_server("tcp://127.0.0.1:0", $errornum, $errorstr, $flags);
    phpt_notify_server_start($server);

    for ($i=0; $i < 3; $i++) {
        $upstream = stream_socket_client("tcp://{{ ADDR }}", $errornum, $errorstr, 30, STREAM_CLIENT_CONNECT);
        stream_set_blocking($upstream, false);

        $conn = stream_socket_accept($server);
        stream_set_blocking($conn, true);

        // reading CONNECT request headers
        while (($line = fgets($conn)) !== false) {
            if (rtrim($line) === '') break; // empty line means end of headers
        }

        // successful CONNECT response
        fwrite($conn, "HTTP/1.0 200 Connection established\r\n\r\n");

        // tunnel data
        stream_set_blocking($conn, false);
        while (!feof($conn) && !feof($upstream)) {
            $clientData = fread($conn, 8192);
            if ($clientData !== false && $clientData !== '') {
                fwrite($upstream, $clientData);
            }

            $serverData = fread($upstream, 8192);
            if ($serverData !== false && $serverData !== '') {
                fwrite($conn, $serverData);
            }
        }
        fclose($conn);
        fclose($upstream);
        phpt_wait();
    }
CODE;

$clientCode = <<<'CODE'
    $sslOptions = [
        [],
        ['crypto_method' => STREAM_CRYPTO_METHOD_TLSv1_2_CLIENT],
        ['crypto_method' => STREAM_CRYPTO_METHOD_TLSv1_3_CLIENT],
    ];
    foreach ($sslOptions as $options) {
        $clientCtx = stream_context_create([
            'ssl' => $options + ['cafile' => '%s'],
            "http" => [
                "proxy" => "tcp://{{ ADDR }}"
            ],
        ]);

        $fp = fopen("https://www.php.net/", 'r', false, $clientCtx);
        var_dump(stream_get_meta_data($fp)['crypto']['protocol']);
        var_dump(stream_get_contents($fp));
        fclose($fp);
        phpt_notify('proxy');
    }

    phpt_notify('server');
CODE;
$clientCode = sprintf($clientCode, $caFile);

include 'ServerClientTestCase.inc';
ServerClientTestCase::getInstance()->run($clientCode, [
    'server' => $serverCode,
    'proxy' => $proxyCode,
]);
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/https_proxy_crypto_method_ca.pem.tmp');
@unlink(__DIR__ . '/https_proxy_crypto_method.pem.tmp');
?>
--EXPECT--
string(7) "TLSv1.2"
string(19) "Hello from server 0"
string(7) "TLSv1.2"
string(19) "Hello from server 1"
string(7) "TLSv1.3"
string(19) "Hello from server 2"
