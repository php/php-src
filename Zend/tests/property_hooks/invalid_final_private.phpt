--TEST--
Property hook cannot be both final and private
--FILE--
<?php

class Test {
    private $prop { final get; }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop has conflicting modifiers final and private on its get hook in %s on line %d
