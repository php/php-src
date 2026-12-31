--TEST--
Network-path reference Location header ("//host/path") is resolved against the current scheme
--DESCRIPTION--
RFC 3986 section 4.2 / RFC 9110 section 10.2.2: a Location value starting with "//"
replaces authority and path and keeps the scheme. It must not be treated as an absolute
path on the original host.
--FILE--
<?php
$serverCode = <<<'CODE'
$server = stream_socket_server("tcp://127.0.0.1:0", $errno, $errstr);
phpt_notify_server_start($server);
$addr = stream_socket_get_name($server, false);

for ($n = 0; $n < 2; $n++) {
    $conn = stream_socket_accept($server, 10);
    if (!$conn) {
        break;
    }
    $req = fgets($conn);
    $host = '';
    while (($line = trim(fgets($conn))) !== '') {
        if (stripos($line, 'Host:') === 0) {
            $host = trim(substr($line, 5));
        }
    }
    $uri = explode(' ', $req)[1];
    if ($n < 1) {
        fwrite($conn, "HTTP/1.1 302 Found\r\nLocation: //$addr/target\r\nContent-Length: 0\r\n\r\n");
    } else {
        $body = "uri=$uri host_is_server=" . ($host === $addr ? 'yes' : 'no');
        fwrite($conn, "HTTP/1.1 200 OK\r\nContent-Length: " . strlen($body) . "\r\n\r\n$body");
    }
    fclose($conn);
}
CODE;

$clientCode = <<<'CODE'
$ctx = stream_context_create(['http' => ['follow_location' => 1]]);
echo @file_get_contents("http://{{ ADDR }}/a/b", false, $ctx), "\n";
CODE;

include sprintf("%s/../../../openssl/tests/ServerClientTestCase.inc", __DIR__);
ServerClientTestCase::getInstance()->run($clientCode, $serverCode);
?>
--EXPECT--
uri=/target host_is_server=yes
