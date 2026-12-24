--TEST--
class_alias(): Fatal error in autoloader is not followed by a "Class not found" warning
--EXTENSIONS--
zend_test
--FILE--
<?php

spl_autoload_register(function ($class) {
    zend_test_error_unwind(E_ERROR, 'test error');
    echo "Not reached (autoloader)\n";
});

register_shutdown_function(function () {
    echo "Shutdown\n";
    $error = error_get_last();
    var_dump($error['type'] === E_ERROR, $error['message']);
});

class_alias('Missing', 'Alias');

echo "Not reached (main)\n";

?>
--EXPECTF--
Fatal error: test error in %s on line %d
Shutdown
bool(true)
string(10) "test error"
