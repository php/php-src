--TEST--
PFA preserves late static binding of static methods
--FILE--
<?php

trait T {
    public static function ts($a) {
        return static::class . '::' . __FUNCTION__ . $a;
    }
}

class A {
    public static function s($a) {
        return __METHOD__ . '/' . static::class . $a;
    }

    public static function __callStatic($name, $args) {
        return __METHOD__ . '/' . static::class . '/' . $name . $args[0];
    }
}

class B extends A {
    public static function viaParent() {
        return [parent::s(1), parent::s(...)(1), parent::s(?)(1)];
    }
}

class C extends B {
    /* Must not be called by parent::s(?) in B */
    public static function s($a) {
        return __METHOD__ . $a;
    }
}

abstract class P {
    public function __construct(public $a) {}

    public static function make($a) {
        return new static($a);
    }
}

class Q extends P {}

class U {
    use T;
}

class V extends U {}

class MyDateTime extends DateTimeImmutable {}

function show(string $label, ...$results) {
    echo $label, ': ', implode(' | ', $results), "\n";
}

/* Each line shows the result of a direct call, a FCC, and a PFA */

show('Inherited static method',
    B::s(1), B::s(...)(1), B::s(?)(1));

show('parent::', ...C::viaParent());

show('__callStatic()',
    B::undef(1), B::undef(...)(1), B::undef(?)(1));

show('new static',
    Q::make(1)::class, Q::make(...)(1)::class, Q::make(?)(1)::class);

show('Static trait method',
    V::ts(1), V::ts(...)(1), V::ts(?)(1));

show('Internal static method',
    MyDateTime::createFromFormat('Y-m-d', '2020-01-01')::class,
    MyDateTime::createFromFormat(...)('Y-m-d', '2020-01-01')::class,
    MyDateTime::createFromFormat(?, '2020-01-01')('Y-m-d')::class);

?>
--EXPECT--
Inherited static method: A::s/B1 | A::s/B1 | A::s/B1
parent::: A::s/C1 | A::s/C1 | A::s/C1
__callStatic(): A::__callStatic/B/undef1 | A::__callStatic/B/undef1 | A::__callStatic/B/undef1
new static: Q | Q | Q
Static trait method: V::ts1 | V::ts1 | V::ts1
Internal static method: MyDateTime | MyDateTime | MyDateTime
