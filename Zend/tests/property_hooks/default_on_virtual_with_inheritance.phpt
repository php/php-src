--TEST--
Virtual property cannot have default value
--FILE--
<?php

class A {
    public $prop { get {} set {} }
}

class B extends A {
    public $prop = 0 {
        get {}
        set {}
    }
}

?>
--EXPECTF--
Fatal error: Property B::$prop is virtual and cannot have a default value in %s on line %d
