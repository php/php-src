--TEST--
iterable\ calls compiled into loops behave like the functions (strict_types=1)
--FILE--
<?php
declare(strict_types=1);
require __DIR__ . '/loop_harness.inc';
/* The cases are compiled in this file, so that they are strict. */
compare(eval('declare(strict_types=1);' . substr(file_get_contents(__DIR__ . '/loop_cases.inc'), 5)));
?>
--EXPECT--
560 comparisons, 0 different
