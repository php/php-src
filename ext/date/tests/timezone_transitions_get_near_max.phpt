--TEST--
timezone_transitions_get: near max
--SKIPIF--
<?php if (PHP_INT_SIZE != 8) die("skip 64-bit only"); ?>
--FILE--
<?php
$z = new DateTimeZone("America/New_York");
/* Start a year early as timelib overflows on the year after PHP_INT_MAX */
$begin = PHP_INT_MAX - 366 * 86400;
foreach ($z->getTransitions($begin, PHP_INT_MAX) as $t) {
    echo $t['ts'], ' ', $t['time'], ' ', $t['offset'], ' ', $t['abbr'], "\n";
}
?>
--EXPECT--
9223372036823153407 +292277026595-12-04T15:30:07+00:00 -18000 EST
9223372036831590000 +292277026596-03-11T07:00:00+00:00 -14400 EDT
9223372036852149600 +292277026596-11-04T06:00:00+00:00 -18000 EST
