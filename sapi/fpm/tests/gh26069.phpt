--TEST--
FPM: GH-26069 - getenv() does not find FastCGI params with 3-character names
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
[global]
error_log = {{FILE:LOG}}
[unconfined]
listen = {{ADDR}}
pm = static
pm.max_children = 1
EOT;

$code = <<<EOT
<?php
var_dump(getenv('ABC'));
var_dump(getenv('ABCD'));
var_dump(\$_SERVER['ABC']);
EOT;

$tester = new FPM\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$tester->request(headers: ['ABC' => 'xyz', 'ABCD' => 'wxyz'])->expectBody([
    'string(3) "xyz"',
    'string(4) "wxyz"',
    'string(3) "xyz"',
]);
$tester->terminate();
$tester->close();

?>
Done
--EXPECT--
Done
--CLEAN--
<?php
require_once "tester.inc";
FPM\Tester::clean();
?>
