--TEST--
Trait property hook conflict
--FILE--
<?php

trait T {
    public $prop {
        get { echo __METHOD__, "\n"; }
        set { echo __METHOD__, "\n"; }
    }
}

class C {
    use T;

    public $prop {
        get { echo __METHOD__, "\n"; }
        set { echo __METHOD__, "\n"; }
    }
}

?>
--EXPECTF--
Fatal error: Property C::$prop is declared by both C and T, and hooked properties cannot be merged in %s on line %d
