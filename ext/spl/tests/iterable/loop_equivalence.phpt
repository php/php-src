--TEST--
iterable\ calls compiled into loops behave like the functions
--FILE--
<?php
require __DIR__ . '/loop_harness.inc';
compare(require __DIR__ . '/loop_cases.inc');
?>
--EXPECT--
560 comparisons, 0 different
