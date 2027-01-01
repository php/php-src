--TEST--
set parameter must not be variadic
--FILE--
<?php

class Test {
    public $prop {
        set(...$value) {}
    }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop has a variadic set hook parameter $value in %s on line %d
