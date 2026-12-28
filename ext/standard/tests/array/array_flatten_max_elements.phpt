--TEST--
array_flatten() with a result that has too many elements
--FILE--
<?php
$inner = array_fill(0, 1 << 15, 0);
$outer = array_fill(0, 1 << 15, $inner);

try {
    array_flatten($outer, 1);
} catch (Error $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}
?>
--EXPECTF--
Error: The total number of elements must be lower than %d
