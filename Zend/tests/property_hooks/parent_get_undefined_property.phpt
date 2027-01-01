--TEST--
Using parent::$prop::get() with undefined property
--FILE--
<?php

class P {}

class C extends P {
    public $prop {
        get {
            return parent::$prop::get();
        }
    }
}

$c = new C();
try {
    var_dump($c->prop);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
Error: Property P::$prop is undefined
