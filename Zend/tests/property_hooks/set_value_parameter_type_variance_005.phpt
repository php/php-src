--TEST--
set $value parameter variance
--FILE--
<?php

class Test {
    public string $prop {
        set($prop) {}
    }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop has type string, so its set hook parameter $prop must declare a type in %s on line %d
