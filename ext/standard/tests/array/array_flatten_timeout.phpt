--TEST--
array_flatten() stops at the time limit in the first pass
--SKIPIF--
<?php
if (getenv("SKIP_SLOW_TESTS")) die("skip slow test");
?>
--FILE--
<?php
/* Each level contains the level below it two times, so the first pass must go
 * into 2^40 arrays. The result has no values. */
$levels = [];
$array = [];
for ($i = 0; $i < 40; $i++) {
    $array = [$array, $array];
    $levels[] = $array;
}

register_shutdown_function(function () use ($levels) {
    /* A call with depth 1 reads the recursion flag of its input. No level must
     * have the flag after the timeout. */
    foreach ($levels as $level) {
        try {
            array_flatten($level, 1);
        } catch (Throwable $e) {
            echo $e::class, ': ', $e->getMessage(), "\n";
        }
    }
    echo "The shutdown function runs\n";
});

set_time_limit(1);
array_flatten($array);
?>
never reached here
--EXPECTF--
Fatal error: Maximum execution time of 1 second exceeded in %s on line %d
The shutdown function runs
