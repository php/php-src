--TEST--
set $value parameter variance
--FILE--
<?php

class Test {
    public X $prop {
        set(Y $prop) {}
    }
}

interface X {}
interface Y {}

?>
--EXPECTF--
Fatal error: Property Test::$prop requires its set hook parameter $prop to accept X or a supertype, but Y was declared in %s on line %d
