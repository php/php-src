--TEST--
zend_error_unwind() in autoloader during inheritance
--EXTENSIONS--
zend_test
--FILE--
<?php

spl_autoload_register(function ($class) {
    /* Fatal error that unwinds the stack through the linking of A, which
     * must not report it as an uncaught exception. */
    zend_test_error_unwind(E_ERROR, 'test error');
    echo "Not reached (autoloader)\n";
});

class P {
    function f(): P {}
}

if (true) {
    class A extends P {
        /* Checking the variance of the return type autoloads Missing */
        function f(): Missing {}
    }
}

echo "Not reached (main)\n";

?>
--EXPECTF--
Fatal error: test error in %s on line %d
