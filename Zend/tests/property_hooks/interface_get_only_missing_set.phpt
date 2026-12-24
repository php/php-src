--TEST--
A get-only virtual property cannot satisfy an interface write requirement
--FILE--
<?php

interface I {
    public int $prop { get; set; }
}

class C implements I {
    public int $prop { get => 42; }
}

?>
--EXPECTF--
Fatal error: Property C::$prop must be writable to satisfy I::$prop, but is virtual and get-only in %s on line %d
