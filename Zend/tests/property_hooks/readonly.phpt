--TEST--
Hooked properties cannot be readonly
--FILE--
<?php

class Test {
    public readonly int $prop { get; set; }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop is readonly and cannot declare hooks in %s on line %d
