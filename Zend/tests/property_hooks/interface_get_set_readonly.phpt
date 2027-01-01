--TEST--
readonly property does not satisfy get/set interface property
--FILE--
<?php
interface I {
    public int $prop { get; set; }
}
class C implements I {
    public function __construct(public readonly int $prop) {}
}
?>
--EXPECTF--
Fatal error: Property C::$prop must be writable to satisfy I::$prop, but is readonly in %s on line %d
