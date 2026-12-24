--TEST--
zend_error_unwind() in autoloader during inheritance is reported at the position of the error
--EXTENSIONS--
zend_test
--INI--
fatal_error_backtraces=On
--FILE--
<?php

spl_autoload_register(function ($class) {
    if ($class === 'B') {
        class B extends Missing {}
    } else {
        zend_test_error_unwind(E_ERROR, 'test error');
        echo "Not reached (autoloader)\n";
    }
});

register_shutdown_function(function () {
    $error = error_get_last();
    var_dump($error['line']);
});

class P {
    function f(): P {}
}

class A extends P {
    /* Checking the variance of the return type autoloads B, which
     * autoloads Missing while A has variance dependencies */
    function f(): B {}
}

echo "Not reached (main)\n";

?>
--EXPECTF--
Fatal error: test error in %s on line 7
Stack trace:
#0 %s(7): zend_test_error_unwind(1, 'test error')
#1 %s(5): {closure:%s:3}('Missing')
#2 %s(21): {closure:%s:3}('B')
#3 {main}
int(7)
