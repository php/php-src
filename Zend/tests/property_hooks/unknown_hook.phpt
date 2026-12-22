--TEST--
Unknown property hook
--FILE--
<?php

class Test {
    public $prop {
        foobar {}
    }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop has unknown hook "foobar", expected "get" or "set" in %s on line %d
