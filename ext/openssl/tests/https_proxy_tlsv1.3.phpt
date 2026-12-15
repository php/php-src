--TEST--
HTTPS through a proxy negotiates TLS 1.3 by default
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!function_exists("proc_open")) die("skip no proc_open");
if (!@stream_socket_server('tlsv1.3://127.0.0.1:0')) die("skip TLS 1.3 not available");
?>
--FILE--
<?php
$certFile = __DIR__ . DIRECTORY_SEPARATOR . 'https_proxy_tlsv1.3.pem.tmp';

$serverCode = <<<'CODE'
    $flags = STREAM_SERVER_BIND|STREAM_SERVER_LISTEN;
    $ctx = stream_context_create(['ssl' => [
        'local_cert' => '%s',
    ]]);

    $server = stream_socket_server('tcp://127.0.0.1:0', $errno, $errstr, $flags, $ctx);
    phpt_notify_server_start($server);

    $conn = stream_socket_accept($server, 3);

    // reading CONNECT request headers
    while (($line = fgets($conn)) !== false) {
        if (rtrim($line) === '') break; // empty line means end of headers
    }

    // successful CONNECT response
    fwrite($conn, "HTTP/1.0 200 Connection established\r\n\r\n");

    stream_socket_enable_crypto($conn, true, STREAM_CRYPTO_METHOD_TLS_SERVER);

    // reading request headers
    while (($line = fgets($conn)) !== false) {
        if (rtrim($line) === '') break; // empty line means end of headers
    }

    fwrite($conn, "HTTP/1.0 200 OK\r\n\r\n" . stream_get_meta_data($conn)['crypto']['protocol']);
    fclose($conn);
CODE;
$serverCode = sprintf($serverCode, $certFile);

$clientCode = <<<'CODE'
    $ctx = stream_context_create([
        'ssl' => [
            'verify_peer' => false,
            'verify_peer_name' => false,
        ],
        'http' => [
            'proxy' => 'tcp://{{ ADDR }}',
        ],
    ]);

    var_dump(file_get_contents('https://www.php.net/', false, $ctx));
CODE;

include 'CertificateGenerator.inc';
$certificateGenerator = new CertificateGenerator();
$certificateGenerator->saveNewCertAsFileWithKey('www.php.net', $certFile);

include 'ServerClientTestCase.inc';
ServerClientTestCase::getInstance()->run($clientCode, $serverCode);
?>
--CLEAN--
<?php
@unlink(__DIR__ . DIRECTORY_SEPARATOR . 'https_proxy_tlsv1.3.pem.tmp');
?>
--EXPECT--
string(7) "TLSv1.3"
