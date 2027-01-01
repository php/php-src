--TEST--
Override attribute is not satisfied by unilateral virtual property
--FILE--
<?php

class A {
    public $prop {
        set {}
    }
}

class B extends A {
    public $prop {
        #[Override]
        get => parent::$prop::get();
    }
}

?>
--EXPECTF--
Fatal error: Property B::$prop has #[\Override] on its get hook, but no matching parent property operation exists in %s on line %d
