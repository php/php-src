--TEST--
FPM: GH-26205 - access.format with an unterminated %{ is rejected without reading past the string
--SKIPIF--
<?php
include "skipif.inc";
?>
--FILE--
<?php

require_once "tester.inc";

$cfg = <<<EOT
[global]
error_log = {{FILE:LOG}}
[unconfined]
listen = {{ADDR}}
access.log = {{FILE:LOG:ACC}}
access.format = "%{abc"
pm = static
pm.max_children = 1
EOT;

$tester = new FPM\Tester($cfg);
$tester->testConfig();

?>
Done
--EXPECT--
WARNING: missing closing embrace in the access.format
ERROR: [pool unconfined] wrong format for access.format '%{abc'
ERROR: failed to post process the configuration
ERROR: FPM initialization failed
Done
--CLEAN--
<?php
require_once "tester.inc";
FPM\Tester::clean();
?>
