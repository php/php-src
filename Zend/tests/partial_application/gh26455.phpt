--TEST--
GH-26455: Partial application of parent::method(?) calls the overriding method of the child class
--CREDITS--
tilaven
--FILE--
<?php

class A {
    function m($a) { return "A$a"; }
    static function s($a) { return "A$a"; }
    function viaSelf($a) { return self::m(?)($a); }
}

class B extends A {
    function m($a) { return "B$a"; }
    static function s($a) { return "B$a"; }

    function test() {
        echo parent::m(1), " ", parent::m(...)(1), " ", parent::m(?)(1), "\n";
        echo parent::s(1), " ", parent::s(...)(1), " ", parent::s(?)(1), "\n";
        echo A::m(1), " ", A::m(...)(1), " ", A::m(?)(1), "\n";
        echo $this->viaSelf(1), "\n";
    }
}

(new B)->test();

?>
--EXPECT--
A1 A1 A1
A1 A1 A1
A1 A1 A1
A1
