--TEST--
Using parent::$prop::get() in class with no parent
--FILE--
<?php

class Foo {
    public $prop {
        get => parent::$prop::get();
    }
}

$foo = new Foo();
try {
    var_dump($foo->prop);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
Error: Property Foo::$prop cannot call parent::$prop::get() because the class has no parent
