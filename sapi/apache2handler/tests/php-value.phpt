--TEST--
Apache: php_value and php_admin_value directives
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
php_value precision 9
php_admin_value memory_limit 123M
EOT;

$code = <<<EOT
<?php
var_dump(ini_get('precision'), ini_set('precision', '10'));
var_dump(ini_get('memory_limit'), ini_set('memory_limit', '124M'));
EOT;

$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request()->expectBody([
    'string(1) "9"',
    'string(1) "9"',
    'string(4) "123M"',
    'bool(false)',
]);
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
