--TEST--
zend_error_unwind() in a finally block replaces the graceful exit of a destroyed fiber
--EXTENSIONS--
zend_test
--FILE--
<?php

register_shutdown_function(function () {
    echo "Shutdown\n";
});

$fiber = new Fiber(function () {
    try {
        try {
            Fiber::suspend();
        } finally {
            echo "Finally\n";
            /* Fatal error that unwinds the stack */
            zend_test_error_unwind(E_ERROR, 'test error');
            echo "Not reached (finally)\n";
        }
    } finally {
        echo "Not reached (outer finally)\n";
    }
    echo "Not reached (fiber)\n";
});
$fiber->start();

unset($fiber); // Destroy fiber object, unwinding it with a graceful exit.

echo "Not reached (main)\n";

?>
--EXPECTF--
Finally

Fatal error: test error in %s on line %d
Shutdown
