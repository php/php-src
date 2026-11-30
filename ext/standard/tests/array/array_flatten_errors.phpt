--TEST--
array_flatten() errors
--FILE--
<?php
foreach ([-1, PHP_INT_MIN] as $depth) {
    try {
        array_flatten([1, [2]], $depth);
    } catch (ValueError $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }
}

try {
    array_flatten('not an array');
} catch (TypeError $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    array_flatten([1, [2]], INF);
} catch (TypeError $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

var_dump(array_flatten([1, [2]], null));
?>
--EXPECTF--
ValueError: array_flatten(): Argument #2 ($depth) must be greater than or equal to 0
ValueError: array_flatten(): Argument #2 ($depth) must be greater than or equal to 0
TypeError: array_flatten(): Argument #1 ($array) must be of type array, string given
TypeError: array_flatten(): Argument #2 ($depth) must be of type int, float given

Deprecated: array_flatten(): Passing null to parameter #2 ($depth) of type int is deprecated in %s on line %d
array(2) {
  [0]=>
  int(1)
  [1]=>
  array(1) {
    [0]=>
    int(2)
  }
}
