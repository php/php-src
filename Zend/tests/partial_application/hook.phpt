--TEST--
Parent property hook call can not be partially applied
--FILE--
<?php

class C {
    public $a {
        set($value) { var_dump($value); }
    }
}

class D extends C {
    public $a {
        set($value) {
            $f = parent::$a::set(?);
        }
    }
}

$d = new D();
$d->a = 1;

?>
--EXPECTF--
Fatal error: Property parent::$a cannot have its set hook converted to a Closure in %s on line %d
