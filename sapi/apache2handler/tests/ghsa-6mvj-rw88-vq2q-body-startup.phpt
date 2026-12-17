--TEST--
Apache: GHSA-6mvj-rw88-vq2q - ErrorDocument for request body error on request startup
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
ErrorDocument 400 /error.php
EOT;

$code = [
    'index.php' => <<<EOT
    <?php
    echo "Test\n";
    EOT,
    'error.php' => <<<EOT
    <?php
    echo "Error \$_SERVER[REDIRECT_STATUS]\n";
    EOT,
];

$multipart = "--boundary\r\nContent-Disposition: form-data; name=\"name\"\r\n\r\nvalue";

$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request(
    headers: ['Content-Type' => 'application/x-www-form-urlencoded', 'Transfer-Encoding' => 'chunked'],
    body: "invalid\r\n"
)->expectStatus(400)->expectBody('Error 400');
$tester->request(
    headers: ['Content-Type' => 'multipart/form-data; boundary=boundary', 'Transfer-Encoding' => 'chunked'],
    body: dechex(strlen($multipart)) . "\r\n$multipart\r\ninvalid\r\n"
)->expectStatus(400)->expectBody('Error 400');
$tester->request()->expectStatus(200)->expectBody('Test');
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
