--TEST--
Allow calling parent set in property hooks
--FILE--
<?php

class A {
    private int $prop;
}

class B extends A {
    public int $prop {
        get => parent::$prop::get();
    }
}

$b = new B;
try {
    var_dump($b->prop);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
Error: Property A::$prop is private and cannot be accessed by a child hook
