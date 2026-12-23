--TEST--
class_alias(): Reserved name error in autoloader is not followed by a "Class not found" warning
--FILE--
<?php

spl_autoload_register(function ($class) {
    class_alias('stdClass', 'self');
    echo "Not reached (autoloader)\n";
});

register_shutdown_function(function () {
    echo "Shutdown\n";
    $error = error_get_last();
    var_dump($error['type'] === E_COMPILE_ERROR, $error['message']);
});

class_alias('Missing', 'Alias');

echo "Not reached (main)\n";

?>
--EXPECTF--
Fatal error: Cannot use "self" as a class alias as it is reserved in %s on line %d
Shutdown
bool(true)
string(52) "Cannot use "self" as a class alias as it is reserved"
