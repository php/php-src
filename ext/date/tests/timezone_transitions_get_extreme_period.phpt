--TEST--
timezone_transitions_get: extreme period length
--SKIPIF--
<?php if (PHP_INT_SIZE != 8) die("skip 64-bit only"); ?>
--FILE--
<?php
$z = new DateTimeZone("America/New_York");
$o = $z->getTransitions(0, PHP_INT_MAX);
?>
--EXPECTF--
Fatal error: Allowed memory size of %d bytes exhausted %s
