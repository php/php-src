--TEST--
Apache: GHSA-6mvj-rw88-vq2q - ErrorDocument for request body error in the script
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
LimitRequestBody 8
ErrorDocument 400 /error.php
ErrorDocument 413 /error.php
php_admin_flag enable_post_data_reading Off
EOT;

$code = [
    'index.php' => <<<EOT
    <?php
    var_dump(file_get_contents('php://input'));
    echo "after\n";
    EOT,
    'error.php' => <<<EOT
    <?php
    echo "Error \$_SERVER[REDIRECT_STATUS]\n";
    EOT,
];

$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request(headers: ['Transfer-Encoding' => 'chunked'], body: "4\r\ntest\r\ninvalid\r\n")
    ->expectStatus(400)
    ->expectBody('Error 400');
$tester->request(body: 'too long body')
    ->expectStatus(413)
    ->expectBody('Error 413');
$tester->request(body: 'test')
    ->expectStatus(200)
    ->expectBody(['string(4) "test"', 'after']);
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
