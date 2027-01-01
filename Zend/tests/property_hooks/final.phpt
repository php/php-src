--TEST--
Final hooks
--FILE--
<?php

class A {
    public $prop {
        final get { return 42; }
    }
}

class B extends A {
    public $prop {
        get { return 24; }
    }
}

?>
--EXPECTF--
Fatal error: Property A::$prop has a final get hook that cannot be overridden in %s on line %d
