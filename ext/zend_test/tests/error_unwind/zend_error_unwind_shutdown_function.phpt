--TEST--
zend_error_unwind() in a shutdown function with an exception handler stops the remaining shutdown functions
--EXTENSIONS--
zend_test
--FILE--
<?php

set_exception_handler(function ($e) {
    echo "Not reached (exception handler)\n";
});

register_shutdown_function(function () {
    echo "Shutdown 1\n";
    /* Fatal error that unwinds the stack. The exception handler is not
     * called, and the remaining shutdown functions do not run. */
    zend_test_error_unwind(E_ERROR, 'test error');
    echo "Not reached (shutdown 1)\n";
});

register_shutdown_function(function () {
    echo "Not reached (shutdown 2)\n";
});

echo "Main\n";

?>
--EXPECTF--
Main
Shutdown 1

Fatal error: test error in %s on line %d
