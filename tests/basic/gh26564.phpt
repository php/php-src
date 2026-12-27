--TEST--
GH-26564: ini_set('memory_limit', '-1') with max_memory_limit raises the enforced limit
--INI--
memory_limit=32M
max_memory_limit=512M
--FILE--
<?php
ini_set('memory_limit', '-1');
echo ini_get('memory_limit') . PHP_EOL;
$s = str_repeat('a', 50 * 1024 * 1024);
echo strlen($s) . PHP_EOL;
?>
--EXPECT--
512M
52428800
