--TEST--
Using parent::$prop::get() in a different hook
--FILE--
<?php

class A {
    public $foo {
        set {
            parent::$foo::get();
        }
    }
}

?>
--EXPECTF--
Fatal error: Property A::$foo cannot call parent::$foo::get() from its set hook in %s on line %d
