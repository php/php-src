--TEST--
Abstract property without hook is illegal
--FILE--
<?php

class C {
    abstract public $prop;
}

?>
--EXPECTF--
Fatal error: Property C::$prop must declare at least one abstract hook in %s on line %d
