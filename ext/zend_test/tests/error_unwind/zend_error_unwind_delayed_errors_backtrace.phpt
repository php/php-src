--TEST--
zend_error_unwind() keeps its stack trace when delayed errors are emitted before the fatal error
--EXTENSIONS--
zend_test
--INI--
fatal_error_backtraces=On
--FILE--
<?php

spl_autoload_register(function ($class) {
    zend_test_error_unwind(E_ERROR, 'test error');
    echo "Not reached (autoloader)\n";
});

class P {
    function f(): P {}
}

class A extends P implements Countable {
    /* Checking the variance of the return type autoloads B */
    function f(): B {}
    /* The deprecation is delayed until A is linked, so it is emitted right
     * before the fatal error */
    function count() { return 0; }
}

echo "Not reached (main)\n";

?>
--EXPECTF--
Deprecated: Return type of A::count() should either be compatible with Countable::count(): int, or the #[\ReturnTypeWillChange] attribute should be used to temporarily suppress the notice in %s on line 17

Fatal error: test error in %s on line 4
Stack trace:
#0 %s(4): zend_test_error_unwind(1, 'test error')
#1 %s(12): {closure:%s:3}('B')
#2 {main}
