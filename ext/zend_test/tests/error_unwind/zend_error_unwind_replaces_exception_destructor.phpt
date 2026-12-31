--TEST--
zend_error_unwind() in a destructor called during unwinding replaces the pending exception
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

function test() {
    $obj = new FatalDtor();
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
Destructor

Fatal error: test error in %s on line %d
Shutdown
