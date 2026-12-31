--TEST--
zend_error_unwind() does not call the user exception handler
--EXTENSIONS--
zend_test
--FILE--
<?php

set_exception_handler(function ($e) {
    echo "Not reached (exception handler)\n";
});

function test() {
    zend_test_error_unwind(E_ERROR, 'test error');
    echo "Not reached (test)\n";
}

test();

echo "Not reached (main)\n";

?>
--EXPECTF--
Fatal error: test error in %s on line %d
