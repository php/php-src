--TEST--
Class with abstract property hook not declared abstract (inherited 1)
--FILE--
<?php

abstract class A {
    public abstract $prop { get; }
}

class B extends A {
    public $prop { set {} }
}

?>
--EXPECTF--
Fatal error: Property B::$prop must be readable to satisfy A::$prop, but is virtual and set-only in %s on line %d
