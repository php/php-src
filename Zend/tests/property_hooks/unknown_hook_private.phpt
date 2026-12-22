--TEST--
Unknown property hook (private property)
--FILE--
<?php

class Test {
    private $prop {
        foobar {}
    }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop has unknown hook "foobar", expected "get" or "set" in %s on line %d
