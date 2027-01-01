--TEST--
zend_error_unwind() in a fiber destroyed during unwinding replaces the pending exit()
--EXTENSIONS--
zend_test
--FILE--
<?php

function test() {
    $fiber = new Fiber(function () {
        try {
            Fiber::suspend();
        } finally {
            echo "Finally\n";
            /* Fatal error that unwinds the stack */
            zend_test_error_unwind(E_ERROR, 'test error');
            echo "Not reached (fiber)\n";
        }
    });
    $fiber->start();
    exit("Exit\n");
}

register_shutdown_function(function () {
    echo "Shutdown\n";
});

try {
    test();
} catch (Exception $e) {
    echo "Not reached (catch): ", $e->getMessage(), "\n";
}

echo "Not reached (main)\n";

?>
--EXPECTF--
Exit
Finally

Fatal error: test error in %s on line %d
Shutdown
