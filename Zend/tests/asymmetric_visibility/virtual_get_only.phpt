--TEST--
Get-only virtual property must not specify asymmetric visibility
--FILE--
<?php

class Foo {
    public private(set) int $bar {
        get => 42;
    }
}

?>
--EXPECTF--
Fatal error: Property Foo::$bar is virtual and get-only, so it cannot have asymmetric visibility in %s on line %d
