--TEST--
A concrete redeclaration must satisfy a write requirement deferred by an abstract class
--FILE--
<?php

interface I {
    public int $prop { get; set; }
}

abstract class A implements I {
    public public(set) readonly int $prop;
}

class C extends A {
    public public(set) readonly int $prop;
}

?>
--EXPECTF--
Fatal error: Property C::$prop must be writable to satisfy I::$prop, but is readonly in %s on line %d
