--TEST--
A set-only virtual property cannot satisfy an interface read requirement
--FILE--
<?php

interface I {
    public int $prop { get; set; }
}

class C implements I {
    public int $prop { set {} }
}

?>
--EXPECTF--
Fatal error: Property C::$prop must be readable to satisfy I::$prop, but is virtual and set-only in %s on line %d
