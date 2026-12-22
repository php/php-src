--TEST--
Cannot declare final hook in interface
--FILE--
<?php
interface I {
    public $prop { final get; }
}
?>
--EXPECTF--
Fatal error: Property I::$prop has conflicting modifiers abstract and final on its get hook in %s on line %d
