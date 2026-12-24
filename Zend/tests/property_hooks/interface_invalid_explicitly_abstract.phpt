--TEST--
Property hooks in interfaces cannot be explicitly abstract
--FILE--
<?php

interface I {
    public abstract $prop { get; }
}

?>
--EXPECTF--
Fatal error: Property I::$prop is implicitly abstract and cannot be declared abstract in an interface in %s on line %d
