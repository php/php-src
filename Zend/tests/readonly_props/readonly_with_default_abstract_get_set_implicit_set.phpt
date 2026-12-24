--TEST--
Readonly property with default value cannot satisfy a get/set abstract property
--FILE--
<?php

abstract class P {
    public abstract int $prop { get; set; }
}

class C extends P {
    public readonly int $prop = 42;
}

?>
--EXPECTF--
Fatal error: Property C::$prop must be writable to satisfy P::$prop, but is readonly in %s on line %d
