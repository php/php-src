--TEST--
array_flatten() stops at the time limit in the second pass
--SKIPIF--
<?php
if (getenv("SKIP_SLOW_TESTS")) die("skip slow test");
?>
--FILE--
<?php
function cpu_time(): float {
    $usage = getrusage();
    return $usage['ru_utime.tv_sec'] + $usage['ru_stime.tv_sec']
        + ($usage['ru_utime.tv_usec'] + $usage['ru_stime.tv_usec']) / 1e6;
}

/* $sparse is a packed array with 2^14 slots and one element. The input
 * contains $sparse two million times at the depth limit. The first pass counts
 * an array at the depth limit in one step. The second pass reads all slots of
 * that array, so it needs much more time than the time limit. */
$sparse = array_fill(0, 1 << 14, 0);
for ($i = 0; $i < (1 << 14) - 1; $i++) {
    unset($sparse[$i]);
}
$array = array_fill(0, 1000, array_fill(0, 2000, $sparse));

register_shutdown_function(function () use (&$start) {
    /* Some builds have no hard timeout. There, a second pass that does not
     * stop gives the same fatal error, but only after it is complete. */
    echo cpu_time() - $start < 3 ? "The call stopped at the time limit\n" : "The call did not stop\n";
});

$start = cpu_time();
set_time_limit(1);
array_flatten($array, 2);
?>
never reached here
--EXPECTF--
Fatal error: Maximum execution time of 1 second exceeded in %s on line %d
The call stopped at the time limit
