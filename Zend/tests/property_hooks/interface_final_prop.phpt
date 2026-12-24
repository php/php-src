--TEST--
Cannot declare final property in interface
--FILE--
<?php
interface I {
    final public $prop { get; set; }
}
?>
--EXPECTF--
Fatal error: Property I::$prop cannot be final in an interface in %s on line %d
