--TEST--
Property hook cannot be both abstract and final
--FILE--
<?php

class Test {
    public abstract $prop { final get; }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop has conflicting modifiers abstract and final on its get hook in %s on line %d
