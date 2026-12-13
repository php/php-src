--TEST--
Test variadic ZPP specifier followed by a required parameter
--EXTENSIONS--
zend_test
--FILE--
<?php

$calls = [
    [],
    [1],
    ['a', 2],
    ['a', 'b', 3],
    ['a', 'b', 'c', 'd', 5],
    ['a', 'b', 'x'],
    ['x'],
];

foreach ($calls as $args) {
    try {
        echo json_encode(zend_variadic_post_args(...$args)), PHP_EOL;
    } catch (Throwable $e) {
        echo $e::class, ': ', $e->getMessage(), PHP_EOL;
    }
}

?>
--EXPECT--
ArgumentCountError: zend_variadic_post_args() expects at least 1 argument, 0 given
{"post":1}
{"0":"a","post":2}
{"0":"a","1":"b","post":3}
{"0":"a","1":"b","2":"c","3":"d","post":5}
TypeError: zend_variadic_post_args(): Argument #3 must be of type int, string given
TypeError: zend_variadic_post_args(): Argument #1 must be of type int, string given
