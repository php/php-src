--TEST--
FPM: GH-18275 - fastcgi_finish_request() must not write subsequent output on keepalive connection
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

function fcgiRecord(int $type, string $content, int $id): string
{
    return pack('CCnnCC', 1, $type, $id, strlen($content), 0, 0) . $content;
}

function fcgiParams(array $params): string
{
    $encoded = '';
    $encodeLength = static fn(int $length): string => $length < 128
        ? chr($length)
        : pack('N', $length | 0x80000000);
    foreach ($params as $name => $value) {
        $encoded .= $encodeLength(strlen($name)) . $encodeLength(strlen($value)) . $name . $value;
    }
    return $encoded;
}

function fcgiRequest(int $id, bool $keep, array $params): string
{
    return fcgiRecord(1, pack('nCxxxxx', 1, $keep ? 1 : 0), $id)
        . fcgiRecord(4, fcgiParams($params), $id)
        . fcgiRecord(4, '', $id)
        . fcgiRecord(5, '', $id);
}

function writeAll($socket, string $data): void
{
    $written = 0;
    $len = strlen($data);
    while ($written < $len) {
        $n = fwrite($socket, substr($data, $written));
        if ($n === false || $n === 0) {
            throw new RuntimeException('Failed to write FastCGI request');
        }
        $written += $n;
    }
}

function readExact($socket, int $length): string
{
    $data = '';
    while (strlen($data) < $length) {
        $chunk = fread($socket, $length - strlen($data));
        if ($chunk === '' || $chunk === false) {
            throw new RuntimeException('Unexpected EOF while reading FastCGI packet');
        }
        $data .= $chunk;
    }
    return $data;
}

function readResponse($socket): array
{
    $stdout = '';
    $stderr = '';
    while (true) {
        $header = unpack('Cversion/Ctype/nrequestId/ncontentLength/CpaddingLength/Creserved', readExact($socket, 8));
        $content = $header['contentLength'] > 0 ? readExact($socket, $header['contentLength']) : '';
        if ($header['paddingLength'] > 0) {
            readExact($socket, $header['paddingLength']);
        }
        if ($header['type'] === 6) {
            $stdout .= $content;
        } elseif ($header['type'] === 7) {
            $stderr .= $content;
        } elseif ($header['type'] === 3) {
            return ['stdout' => $stdout, 'stderr' => $stderr];
        }
    }
}

$marker1 = __DIR__ . '/gh18275-fastcgi-finish-request-keep-conn.marker1';
$marker2 = __DIR__ . '/gh18275-fastcgi-finish-request-keep-conn.marker2';
@unlink($marker1);
@unlink($marker2);

$cfg = <<<EOT
[global]
error_log = {{FILE:LOG}}
[unconfined]
listen = {{ADDR}}
pm = static
pm.max_children = 1
php_admin_flag[display_errors] = off
php_admin_flag[log_errors] = on
php_admin_flag[fastcgi.logging] = on
EOT;

$code = <<<PHP
<?php
if (\$_SERVER['QUERY_STRING'] === 'implicit') {
    header('Location: https://example.com/result', true, 302);
    register_shutdown_function(static function () {
        ob_implicit_flush(true);
        \$first = fastcgi_finish_request();
        \$second = fastcgi_finish_request();
        echo 'X-Risky: yes';
        file_put_contents('$marker1', (\$first ? '1' : '0') . ':' . (\$second ? '1' : '0'));
    });
    return;
}

if (\$_SERVER['QUERY_STRING'] === 'large') {
    header('Location: https://example.com/result2', true, 302);
    register_shutdown_function(static function () {
        fastcgi_finish_request();
        echo str_repeat('Z', 16384);
        trigger_error('post-finish notice', E_USER_NOTICE);
        flush();
        file_put_contents('$marker2', 'ok');
    });
    return;
}

http_response_code(404);
echo "second";
PHP;

$tester = new FPM\Tester($cfg, $code);
$script = $tester->makeSourceFile();
$tester->start();
$tester->expectLogStartNotices();

[$host, $port] = explode(':', $tester->getAddr());
$socket = fsockopen($host, (int) $port);
stream_set_timeout($socket, 5);

$baseParams = [
    'GATEWAY_INTERFACE' => 'FastCGI/1.0',
    'REQUEST_METHOD' => 'GET',
    'SCRIPT_FILENAME' => $script,
    'SCRIPT_NAME' => '/test.php',
    'REQUEST_URI' => '/test.php',
    'SERVER_PROTOCOL' => 'HTTP/1.1',
    'REMOTE_ADDR' => '127.0.0.1',
    'CONTENT_LENGTH' => '0',
];

// Case 1: small post-finish echo with implicit_flush (exact GH-18275 header concatenation)
writeAll($socket, fcgiRequest(1, true, $baseParams + ['QUERY_STRING' => 'implicit']));
$resp1 = readResponse($socket);
[$headers1, $body1] = explode("\r\n\r\n", $resp1['stdout'], 2);

writeAll($socket, fcgiRequest(1, true, $baseParams + ['QUERY_STRING' => 'second_a']));
$resp2 = readResponse($socket);
[$headers2, $body2] = explode("\r\n\r\n", $resp2['stdout'], 2);

// Case 2: large (>8KiB) post-finish echo + FCGI_STDERR + explicit flush()
writeAll($socket, fcgiRequest(1, true, $baseParams + ['QUERY_STRING' => 'large']));
$resp3 = readResponse($socket);
[$headers3, $body3] = explode("\r\n\r\n", $resp3['stdout'], 2);

writeAll($socket, fcgiRequest(1, false, $baseParams + ['QUERY_STRING' => 'second_b']));
$resp4 = readResponse($socket);
[$headers4, $body4] = explode("\r\n\r\n", $resp4['stdout'], 2);

fclose($socket);

var_dump(str_contains($headers1, 'Status: 302 Found'));
var_dump(str_contains($headers1, 'Location: https://example.com/result'));
var_dump($body1 === '');
var_dump($resp1['stderr'] === '');

var_dump(str_starts_with($headers2, "Status: 404 Not Found\r\n"));
var_dump(!str_contains($resp2['stdout'], 'X-Risky'));
var_dump($body2 === 'second');
var_dump($resp2['stderr'] === '');

var_dump(str_contains($headers3, 'Location: https://example.com/result2'));
var_dump($body3 === '');
var_dump($resp3['stderr'] === '');

var_dump(str_starts_with($headers4, "Status: 404 Not Found\r\n"));
var_dump(!str_contains($resp4['stdout'], 'ZZZZ'));
var_dump($body4 === 'second');
var_dump($resp4['stderr'] === '');

var_dump(file_exists($marker1) ? file_get_contents($marker1) : null);
var_dump(file_exists($marker2) ? file_get_contents($marker2) : null);

$tester->terminate();
$tester->close();
?>
Done
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
string(3) "1:0"
string(2) "ok"
Done
--CLEAN--
<?php
require_once "tester.inc";
FPM\Tester::clean();
@unlink(__DIR__ . '/gh18275-fastcgi-finish-request-keep-conn.marker1');
@unlink(__DIR__ . '/gh18275-fastcgi-finish-request-keep-conn.marker2');
?>
