--TEST--
Readonly property with default value cannot satisfy a get/set interface property
--FILE--
<?php

interface I {
    public int $prop { get; set; }
}

class C implements I {
    public readonly int $prop = 42;
}
?>
--EXPECTF--
Fatal error: Property C::$prop must be writable to satisfy I::$prop, but is readonly in %s on line %d
