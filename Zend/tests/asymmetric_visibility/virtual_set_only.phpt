--TEST--
Set-only virtual property must not specify asymmetric visibility
--FILE--
<?php

class Foo {
    public private(set) int $bar {
        set {}
    }
}

?>
--EXPECTF--
Fatal error: Property Foo::$bar is virtual and set-only, so it cannot have asymmetric visibility in %s on line %d
