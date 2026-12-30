--TEST--
Apache: Request and response headers
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$code = <<<EOT
<?php
header('X-Response: response');
http_response_code(404);
echo apache_request_headers()['X-Request'], ' ', apache_response_headers()['X-Response'], "\n";
EOT;

$tester = new Apache2Handler\Tester(code: $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request(headers: ['X-Request' => 'request'])
    ->expectStatus(404)
    ->expectHeader('X-Response', 'response')
    ->expectBody('request response');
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
