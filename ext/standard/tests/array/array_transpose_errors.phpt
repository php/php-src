--TEST--
array_transpose(): errors
--FILE--
<?php

foreach ([
    [1, 2],
    [[1], 'row'],
    [[1], null],
    [[1], new ArrayObject([2])],
] as $input) {
    try {
        array_transpose($input);
    } catch (TypeError $e) {
        echo $e->getMessage(), "\n";
    }
}

try {
    array_transpose('not an array');
} catch (TypeError $e) {
    echo $e->getMessage(), "\n";
}

?>
--EXPECT--
array_transpose(): Argument #1 ($array) must contain only arrays, int given
array_transpose(): Argument #1 ($array) must contain only arrays, string given
array_transpose(): Argument #1 ($array) must contain only arrays, null given
array_transpose(): Argument #1 ($array) must contain only arrays, ArrayObject given
array_transpose(): Argument #1 ($array) must be of type array, string given
