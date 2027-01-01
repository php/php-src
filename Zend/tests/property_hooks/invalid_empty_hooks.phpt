--TEST--
Property hook list must not be empty
--FILE--
<?php

class Test {
    public $prop {}
}

?>
--EXPECTF--
Fatal error: Property Test::$prop must declare at least one hook in %s on line %d
