--TEST--
Virtual get hook allows returning by reference
--FILE--
<?php

class A {
    public $prop;
}

class B extends A {
    private $_prop;
    public $prop {
        &get => $this->_prop;
        set { $this->_prop = $value; }
    }
}

?>
--EXPECTF--
Fatal error: Property B::$prop is backed and cannot have both a by-reference get hook and a set hook in %s on line %d
