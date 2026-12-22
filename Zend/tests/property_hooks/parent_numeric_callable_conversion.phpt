--TEST--
Callable conversion of a parent hook with a numeric property operand
--FILE--
<?php

class A {}

class B extends A
{
    public $prop {
        get => parent::${0}::get(...);
    }
}

?>
--EXPECTF--
Fatal error: A parent property hook cannot be converted to a Closure in %s on line %d
