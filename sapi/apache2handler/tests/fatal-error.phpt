--TEST--
Apache: Fatal error
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
php_admin_flag display_errors Off
php_admin_flag log_errors On
EOT;

$code = <<<EOT
<?php
if (isset(\$_GET['fatal'])) {
    throw new Exception('test');
}
echo "Test\n";
EOT;

$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request('fatal=1')->expectStatus(500)->expectEmptyBody();
$tester->expectLogPattern('/PHP Fatal error:  Uncaught Exception: test/');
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
