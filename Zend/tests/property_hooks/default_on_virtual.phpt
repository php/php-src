--TEST--
Virtual properties cannot have default value
--FILE--
<?php

class Test {
    public $prop = 0 {
        get {}
        set {}
    }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop is virtual and cannot have a default value in %s on line %d
