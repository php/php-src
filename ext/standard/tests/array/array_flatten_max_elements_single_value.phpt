--TEST--
array_flatten() with too many elements when the last value is not an array
--FILE--
<?php
/* The nested arrays give HT_MAX_SIZE - 1 values, and the last value gets to
 * the limit. The function counts the nested arrays at the
 * depth limit without a visit of each value, so the test is quick. */
$inner = array_fill(0, 1 << 15, 0);
$count = PHP_INT_SIZE === 4 ? (1 << 10) - 1 : (1 << 15) - 1;
$outer = array_fill(0, $count, $inner);
$outer[] = array_fill(0, (1 << 15) - 1, 0);
$outer[] = 'last';

try {
    array_flatten($outer, 1);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}
?>
--EXPECTF--
Error: The total number of elements must be lower than %d
