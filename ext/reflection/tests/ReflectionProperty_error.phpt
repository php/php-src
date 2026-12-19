--TEST--
Test ReflectionProperty class errors.
--FILE--
<?php

class C {
    public static $p;
}

try {
    new ReflectionProperty();
} catch (Throwable $re) {
    echo "Ok - ", $re::class, ': ', $re->getMessage(), "\n";
}
try {
    new ReflectionProperty('C::p');
} catch (Throwable $re) {
    echo "Ok - ", $re::class, ': ', $re->getMessage(), "\n";
}

try {
    new ReflectionProperty('C', 'p', 'x');
} catch (Throwable $re) {
    echo "Ok - ", $re::class, ': ', $re->getMessage(), "\n";
}

?>
--EXPECT--
Ok - ArgumentCountError: ReflectionProperty::__construct() expects exactly 2 arguments, 0 given
Ok - ArgumentCountError: ReflectionProperty::__construct() expects exactly 2 arguments, 1 given
Ok - ArgumentCountError: ReflectionProperty::__construct() expects exactly 2 arguments, 3 given
