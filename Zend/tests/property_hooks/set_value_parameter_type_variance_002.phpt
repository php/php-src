--TEST--
set $value parameter variance
--FILE--
<?php

class Test {
    public string|array $prop {
        set(string $prop) {}
    }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop requires its set hook parameter $prop to accept array|string or a supertype, but string was declared in %s on line %d
