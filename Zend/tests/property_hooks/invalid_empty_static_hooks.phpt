--TEST--
An empty hook list on a static property reports the missing hook first
--FILE--
<?php

class Test {
    public static $prop {}
}

?>
--EXPECTF--
Fatal error: Property Test::$prop must declare at least one hook in %s on line %d
