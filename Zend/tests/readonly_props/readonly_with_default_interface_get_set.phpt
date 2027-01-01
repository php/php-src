--TEST--
Readonly public(set) property with default value does not satisfy get/set interface property
--FILE--
<?php

interface I {
    public int $prop { get; set; }
}

// does not satisfy set
class C implements I {
    public public(set) readonly int $prop = 42;
}
?>
--EXPECTF--
Fatal error: Property C::$prop must be writable to satisfy I::$prop, but is readonly in %s on line %d
