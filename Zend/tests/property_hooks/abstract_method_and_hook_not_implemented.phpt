--TEST--
A class can have both an outstanding abstract method and an outstanding property hook
--FILE--
<?php

interface I
{
    public function run(): void;

    public int $prop { set; }
}

class C implements I {
    public int $prop { get => 42; }
}

?>
--EXPECTF--
Fatal error: Class C contains 2 abstract members and must therefore be declared abstract or implement the remaining members (I::run, I::$prop::set) in %s on line %d
