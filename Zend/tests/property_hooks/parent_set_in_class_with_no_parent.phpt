--TEST--
Using parent::$prop::set() in a class with no parent
--FILE--
<?php

class Foo {
    public $prop {
        set { parent::$prop::set($value); }
    }
}

$foo = new Foo();
try {
    $foo->prop = 42;
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
Error: Property Foo::$prop cannot call parent::$prop::set() because the class has no parent
