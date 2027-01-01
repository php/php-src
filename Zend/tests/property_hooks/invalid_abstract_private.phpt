--TEST--
Property hook cannot be both abstract and private
--FILE--
<?php

class Test {
    private abstract $prop { get; }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop has conflicting modifiers abstract and private on its get hook in %s on line %d
