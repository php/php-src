--TEST--
Apache: GHSA-6mvj-rw88-vq2q - Internal redirect of mod_cache
--SKIPIF--
<?php
include "skipif.inc";
Apache2Handler\Tester::skipIfModuleNotAvailable('cache', 'cache_disk');
?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
{{LOAD:cache}}
{{LOAD:cache_disk}}
CacheRoot "{{DIR:cache}}"
CacheEnable disk /index.php
LimitRequestBody 16
LogLevel cache:info
EOT;

$code = [
    'index.php' => <<<EOT
    <?php
    if (isset(\$_SERVER['HTTP_IF_NONE_MATCH'])) {
        http_response_code(304);
        header('Cache-Control: no-store');
        flush();
        file_get_contents('php://input');
        exit;
    }
    header('ETag: "test"');
    header('Cache-Control: max-age=0');
    echo "fresh\n";
    EOT,
    'pipelined.php' => <<<EOT
    <?php
    echo "pipelined\n";
    EOT,
];

$pipelined = "GET /pipelined.php HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n";

$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request()->expectStatus(200)->expectBody('fresh');
// The uncacheable 304 response is retried while the script is still running.
$responses = $tester->rawRequest("GET /index.php HTTP/1.1\r\nHost: localhost\r\n\r\n" . $pipelined, 2);
$tester->expectLogPattern('/AH02473/');
$responses[0]->expectStatus(200)->expectBody('fresh');
$responses[1]->expectStatus(200)->expectBody('pipelined');
// The request body that failed to be read must not be used as another request.
$responses = $tester->rawRequest(
    "GET /index.php HTTP/1.1\r\nHost: localhost\r\nContent-Length: " . strlen($pipelined) . "\r\n\r\n" . $pipelined,
    1
);
$tester->expectLogPattern('/AH02473/');
$responses[0]->expectStatus(200)->expectHeader('Connection', 'close')->expectBody('fresh');
$tester->terminate();
$tester->expectLogTerminatingNotices();
$tester->close();

?>
Done
--EXPECT--
Done
--CLEAN--
<?php
require_once "tester.inc";
Apache2Handler\Tester::clean();
?>
