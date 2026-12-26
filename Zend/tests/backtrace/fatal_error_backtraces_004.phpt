--TEST--
Fatal error backtrace - unwind error
--EXTENSIONS--
zend_test
--INI--
fatal_error_backtraces=On
--FILE--
<?php

function f() {
    zend_test_error_unwind(E_ERROR, 'test error');
}

f();

?>
--EXPECTF--
Fatal error: test error in %s on line %d
Stack trace:
#0 %s(%d): zend_test_error_unwind(1, 'test error')
#1 %s(%d): f()
#2 {main}
