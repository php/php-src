--TEST--
Cannot have explicitly abstract property in interface
--FILE--
<?php

interface I {
    abstract public $prop { get; set; }
}

?>
--EXPECTF--
Fatal error: Property I::$prop is implicitly abstract and cannot be declared abstract in an interface in %s on line %d
