--TEST--
set $value parameter variance
--FILE--
<?php

spl_autoload_register(function ($className) {
    echo "Autoloading $className\n";
});

include __DIR__ . "/set_value_parameter_type_variance_004.inc";

?>
--EXPECTF--
Autoloading X
Autoloading Y

Fatal error: Property Test::$prop requires its set hook parameter $prop to accept X or a supertype, but Y was declared in %s on line %d
