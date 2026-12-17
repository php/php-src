--TEST--
FPM: GHSA-626f-5vcj-8h2p - the buffered request body is removed when the client aborts during request startup
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

function record(int $type, string $content): string
{
    return pack('CCnnCC', 1, $type, 1, strlen($content), 0, 0) . $content;
}

function params(array $params): string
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

$uploadDir = sys_get_temp_dir() . '/fpm-ghsa-626f-5vcj-8h2p-urlencoded';
@mkdir($uploadDir);

$cfg = <<<CFG
[global]
error_log = {{FILE:LOG}}
[unconfined]
listen = {{ADDR}}
pm = static
pm.max_children = 1
php_admin_value[upload_tmp_dir] = $uploadDir
php_admin_flag[display_errors] = Off
php_admin_flag[log_errors] = On
CFG;

$tester = new FPM\Tester($cfg, '<?php echo "script ran\n";');
$script = $tester->makeSourceFile();
$tester->start();
$tester->expectLogStartNotices();

/* A body over 16 KiB is buffered to a temporary file, and each field nested too
 * deep logs a warning whose write to the closed connection aborts startup */
$body = str_repeat('a' . str_repeat('[]', 65) . '=1&', 1000);

$request = record(1, pack('nCxxxxx', 1, 0)) . record(4, params([
    'GATEWAY_INTERFACE' => 'FastCGI/1.0',
    'REQUEST_METHOD' => 'POST',
    'SCRIPT_FILENAME' => $script,
    'SERVER_PROTOCOL' => 'HTTP/1.1',
    'CONTENT_TYPE' => 'application/x-www-form-urlencoded',
    'CONTENT_LENGTH' => (string) strlen($body),
])) . record(4, '');
foreach (str_split($body, 65535) as $chunk) {
    $request .= record(5, $chunk);
}
$request .= record(5, '');

[$host, $port] = explode(':', $tester->getAddr());
$socket = fsockopen($host, (int) $port);
fwrite($socket, $request);
fclose($socket);

$tester->expectLogPattern('/child \d+ exited with code \d+/', timeoutSeconds: 5);
var_dump(glob($uploadDir . '/*'));

$tester->terminate();
$tester->close();
?>
--EXPECT--
array(0) {
}
--CLEAN--
<?php
require_once "tester.inc";
FPM\Tester::clean();
$uploadDir = sys_get_temp_dir() . '/fpm-ghsa-626f-5vcj-8h2p-urlencoded';
foreach (glob($uploadDir . '/*') as $file) {
    unlink($file);
}
@rmdir($uploadDir);
?>
