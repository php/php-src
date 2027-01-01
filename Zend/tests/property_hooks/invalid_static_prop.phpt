--TEST--
Cannot use hooks for static property (for now)
--FILE--
<?php

class Test {
    public static $prop { get; set; }
}

?>
--EXPECTF--
Fatal error: Property Test::$prop is static and cannot declare hooks in %s on line %d
