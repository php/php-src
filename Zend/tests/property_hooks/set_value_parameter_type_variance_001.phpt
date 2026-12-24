--TEST--
set $value parameter variance
--FILE--
<?php

class Test {
    public $prop {
        set(string $prop) {}
    }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop is untyped, so its set hook parameter $prop cannot declare a type in %s on line %d
