--TEST--
zend_error_unwind() in a destructor called during unwinding replaces the graceful exit of a destroyed fiber
--EXTENSIONS--
zend_test
--FILE--
<?php

class FatalDtor {
    public function __destruct() {
        echo "Destructor\n";
        /* Fatal error that unwinds the stack */
        zend_test_error_unwind(E_ERROR, 'test error');
        echo "Not reached (destructor)\n";
    }
}

register_shutdown_function(function () {
    echo "Shutdown\n";
});

$fiber = new Fiber(function () {
    $obj = new FatalDtor();
    Fiber::suspend();
    echo "Not reached (fiber)\n";
});
$fiber->start();

unset($fiber); // Destroy fiber object, unwinding it with a graceful exit.

echo "Not reached (main)\n";

?>
--EXPECTF--
Destructor

Fatal error: test error in %s on line %d
Shutdown
