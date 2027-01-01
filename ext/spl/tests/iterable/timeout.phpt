--TEST--
iterable\*: max_execution_time applies to infinite sources
--SKIPIF--
<?php
if (getenv("SKIP_SLOW_TESTS")) die("skip slow test");
if (getenv("SKIP_ASAN")) die("skip timeout is not reliable with sanitizers");
?>
--INI--
max_execution_time=1
hard_timeout=10
--FILE--
<?php
iterable\count(iterable\range());
?>
--EXPECTF--
Fatal error: Maximum execution time of 1 second exceeded in %s on line %d
