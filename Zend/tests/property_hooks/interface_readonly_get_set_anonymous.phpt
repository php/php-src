--TEST--
An anonymous class with a readonly property cannot satisfy an interface write requirement
--FILE--
<?php

interface I {
    public int $prop { get; set; }
}

new class implements I {
    public public(set) readonly int $prop;
};

?>
--EXPECTF--
Fatal error: Property I@anonymous%0%s::$prop must be writable to satisfy I::$prop, but is readonly in %s on line %d
