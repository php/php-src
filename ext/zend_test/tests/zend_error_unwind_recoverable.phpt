--TEST--
zend_error_unwind(E_RECOVERABLE_ERROR)
--EXTENSIONS--
zend_test
--FILE--
<?php

set_error_handler(function ($errno, $errstr) {
    echo "Error handler 1 called: $errstr\n";
});

zend_test_error_unwind(E_RECOVERABLE_ERROR, "test recoverable error 1");

set_error_handler(function ($errno, $errstr) {
    echo "Error handler 2 called: $errstr\n";
    return false;
});

zend_test_error_unwind(E_RECOVERABLE_ERROR, "test recoverable error 2");

?>
--EXPECTF--
Error handler 1 called: test recoverable error 1
Error handler 2 called: test recoverable error 2

Recoverable fatal error: test recoverable error 2 in %s on line %d
