--TEST--
Abstract property hook cannot have body
--FILE--
<?php

class Test {
    public abstract $prop {
        get {}
    }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop must declare at least one abstract hook in %s on line %d
