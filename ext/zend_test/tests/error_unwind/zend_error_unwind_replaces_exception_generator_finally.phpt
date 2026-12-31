--TEST--
zend_error_unwind() in the finally block of a generator destroyed during unwinding replaces the pending exception
--EXTENSIONS--
zend_test
--FILE--
<?php

function gen() {
    try {
        yield 1;
    } finally {
        echo "Finally\n";
        /* Fatal error that unwinds the stack */
        zend_test_error_unwind(E_ERROR, 'test error');
        echo "Not reached (generator)\n";
    }
}

function test() {
    $gen = gen();
    $gen->current();
    throw new Exception('pending exception');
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
Finally

Fatal error: test error in %s on line %d
Shutdown
