--TEST--
Cannot use non-public property hook in interface (whole property)
--FILE--
<?php

interface I {
    protected $prop { get; set; }
}

?>
--EXPECTF--
Fatal error: Property I::$prop must be public in an interface in %s on line %d
