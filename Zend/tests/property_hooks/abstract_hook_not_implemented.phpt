--TEST--
Abstract hooks that are not implemented throw an error
--FILE--
<?php

abstract class A {
    public abstract $prop {
        get;
        set {}
    }
}

class B extends A {}

?>
--EXPECTF--
Fatal error: Class B contains 1 abstract property hook and must therefore be declared abstract or implement the remaining property hook (A::$prop::get) in %s on line %d
