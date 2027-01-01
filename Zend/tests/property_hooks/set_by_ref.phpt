--TEST--
set parameter must not be by-reference
--FILE--
<?php

class Test {
    public $prop {
        set(&$value) {}
    }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop has a by-reference set hook parameter $value in %s on line %d
