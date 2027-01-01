--TEST--
Set hook value param must not have a default value
--FILE--
<?php

class B {
    public $x {
        set($value = null) {
            $field = $value;
        }
    }
}

?>
--EXPECTF--
Fatal error: Property B::$x has a set hook parameter $value with a default value in %s on line %d
