--TEST--
GH-25677 (Use-after-free when a destructor calls error_get_last() while the fatal error backtrace is released)
--INI--
fatal_error_backtraces=On
--FILE--
<?php
class D {
    public function __destruct() {
        $e = error_get_last();
        $GLOBALS['trace'] = $e['trace'] ?? null;
    }
}

function f($o) {
    trigger_error('first', E_USER_ERROR);
}

set_error_handler(fn() => true, E_USER_ERROR);
@trigger_error('prior', E_USER_WARNING);
// The frame args of the backtrace hold the only reference to the D object.
f(new D);
// The next error releases that backtrace.
trigger_error('second', E_USER_WARNING);
var_dump($trace);
?>
--EXPECTF--
Deprecated: Passing E_USER_ERROR to trigger_error() is deprecated since 8.4, throw an exception or call exit with a string message instead in %s on line %d

Warning: second in %s on line %d
NULL
