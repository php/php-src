--TEST--
Using parent::$prop::get() in a different property
--FILE--
<?php

class A {
    public $foo {
        get {
            return parent::$bar::get();
        }
    }
}

?>
--EXPECTF--
Fatal error: Property A::$foo cannot call parent::$bar::get() from a hook on a different property in %s on line %d
