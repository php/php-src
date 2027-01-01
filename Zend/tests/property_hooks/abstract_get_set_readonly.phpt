--TEST--
readonly property does not satisfy get/set abstract property
--FILE--
<?php
abstract class P {
    protected abstract int $prop { get; set; }
}
class C extends P {
    public function __construct(protected readonly int $prop) {}
}
?>
--EXPECTF--
Fatal error: Property C::$prop must be writable to satisfy P::$prop, but is readonly in %s on line %d
