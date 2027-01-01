--TEST--
Cannot declare same property hook twice
--FILE--
<?php

class Test {
    public $prop {
        get {}
        get {}
    }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop declares the get hook twice in %s on line %d
