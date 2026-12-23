--TEST--
FPM: GH-16042 - FastCGI name-value pairs split over several FCGI_PARAMS records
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

function request(string $address, array $paramsRecords): string
{
    $request = record(1, pack('nCxxxxx', 1, 0));
    foreach ($paramsRecords as $content) {
        $request .= record(4, $content);
    }
    $request .= record(4, '') . record(5, '');

    [$host, $port] = explode(':', $address);
    $socket = fsockopen($host, (int) $port);
    stream_set_timeout($socket, 10);
    /* The server closes the connection early if the request is malformed. */
    $written = 0;
    while ($written < strlen($request) && ($n = @fwrite($socket, substr($request, $written)))) {
        $written += $n;
    }
    $response = (string) @stream_get_contents($socket);
    fclose($socket);

    return preg_match('/\r\n\r\n(\w+)/', $response, $match) ? $match[1] : 'no response';
}

$cfg = <<<EOT
[global]
error_log = {{FILE:LOG}}
[unconfined]
listen = {{ADDR}}
pm = static
pm.max_children = 1
ping.path = /ping
catch_workers_output = yes
EOT;

$code = <<<'EOT'
<?php
$params = array_filter($_SERVER, fn($name) => str_starts_with($name, 'TEST_'), ARRAY_FILTER_USE_KEY);
ksort($params);
echo md5(serialize($params));
EOT;

$tester = new FPM\Tester($cfg, $code);
$script = $tester->makeSourceFile();
$tester->start();
$tester->expectLogStartNotices();
$address = $tester->getAddr();

$base = [
    'REQUEST_METHOD' => 'GET',
    'SCRIPT_FILENAME' => $script,
    'SCRIPT_NAME' => '/test.php',
    'REQUEST_URI' => '/test.php',
    'SERVER_PROTOCOL' => 'HTTP/1.1',
];
$test = [
    'TEST_EMPTY' => '',
    'TEST_LONG_VALUE' => str_repeat('0123456789', 30),
    'TEST_' . str_repeat('LONG_NAME_', 20) => 'short',
    'TEST_SHORT' => 'a',
];
ksort($test);
$expected = md5(serialize($test));

/* Two records, split at every possible position. */
$encoded = params($test);
$failed = 0;
for ($i = 1; $i < strlen($encoded); $i++) {
    if (request($address, [params($base) . substr($encoded, 0, $i), substr($encoded, $i)]) !== $expected) {
        $failed++;
    }
}
echo 'split in two: ', $failed ? "$failed of " . ($i - 1) . ' failed' : 'ok', "\n";

/* Many records, so that a pair can be split over more than two of them. */
foreach ([1, 7, 100] as $size) {
    $response = request($address, str_split(params($base + $test), $size));
    echo "records of $size: ", $response === $expected ? 'ok' : $response, "\n";
}

/* The leftover of a later record is longer than the one of an earlier record. */
$short = params(['TEST_A' => 'a']);
$long = params(['TEST_B' => str_repeat('b', 30000)]);
$response = request($address, [
    params($base) . substr($short, 0, 3),
    substr($short, 3) . substr($long, 0, 20000),
    substr($long, 20000),
]);
$expected = md5(serialize(['TEST_A' => 'a', 'TEST_B' => str_repeat('b', 30000)]));
echo 'longer leftover: ', $response === $expected ? 'ok' : $response, "\n";

/* A pair that is longer than a record can be. */
$big = ['TEST_BIG' => str_repeat('0123456789', 20000)];
$response = request($address, str_split(params($base + $big), 65535));
echo 'longer than a record: ', $response === md5(serialize($big)) ? 'ok' : $response, "\n";

/* The ping request from the report: more than 8 KiB of params in 8 KiB records. */
$ping = ['SCRIPT_NAME' => '/ping', 'SCRIPT_FILENAME' => '/ping', 'REQUEST_METHOD' => 'GET'];
for ($i = 1; $i <= 1000; $i++) {
    $ping["TEST_ENV_$i"] = 'f';
}
echo 'ping: ', request($address, str_split(params($ping), 8184)), "\n";

/* The stream ends in the middle of a pair, which is still malformed. */
echo 'incomplete pair: ', request($address, [params($base) . substr($long, 0, 100)]), "\n";
echo 'incomplete length: ', request($address, [params($base), "\x80"]), "\n";

/* The only worker still serves the next request. */
echo 'next request: ', request($address, [params($ping)]), "\n";

$tester->terminate();
$tester->expectLogTerminatingNotices();
$tester->close();

?>
Done
--EXPECT--
split in two: ok
records of 1: ok
records of 7: ok
records of 100: ok
longer leftover: ok
longer than a record: ok
ping: pong
incomplete pair: no response
incomplete length: no response
next request: pong
Done
--CLEAN--
<?php
require_once "tester.inc";
FPM\Tester::clean();
?>
