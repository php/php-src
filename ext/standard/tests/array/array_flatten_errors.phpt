--TEST--
array_flatten() with a negative depth
--FILE--
<?php
foreach ([-1, PHP_INT_MIN] as $depth) {
    try {
        array_flatten([1, [2]], $depth);
    } catch (ValueError $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
ValueError: array_flatten(): Argument #2 ($depth) must be greater than or equal to 0
ValueError: array_flatten(): Argument #2 ($depth) must be greater than or equal to 0
