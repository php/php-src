--TEST--
implode() reports a fatal error when the combined string length overflows on 32-bit
--SKIPIF--
<?php
if (PHP_INT_SIZE !== 4) die('skip 32-bit only');
?>
--FILE--
<?php
$parts = array_fill(0, 4096, str_repeat('x', 1024 * 1024));
implode('', $parts);
?>
--EXPECTF--
Fatal error: Possible integer overflow in memory allocation (4293918720 + 1048576) in %s on line %d
