--TEST--
An anonymous class reports both unimplemented hooks of an interface property in a class summary
--FILE--
<?php

interface I {
    public int $prop { get; set; }
}

new class implements I {};

?>
--EXPECTF--
Fatal error: Class I@anonymous%0%s must implement 2 abstract property hooks (I::$prop::get, I::$prop::set) in %s on line %d
