--TEST--
Lazy objects: comparison initializes object
--FILE--
<?php

class C {
    public int $a;
    public $b;

    public function __construct() {
        var_dump(__METHOD__);
    }

    public function __toString() {
        return 'C';
    }
}

$reflector = new ReflectionClass(C::class);

$a = $reflector->newLazyGhost(function ($obj) {
    $obj->__construct();
});

$b = $reflector->newLazyProxy(function ($obj) {
    return new C();
});

var_dump($a > $b);

$a = $reflector->newLazyGhost(function ($obj) {
    $obj->__construct();
});

$b = $reflector->newLazyProxy(function ($obj) {
    return new C();
});

var_dump($a == $b);

$a = $reflector->newLazyGhost(function ($obj) {
    $obj->__construct();
});

var_dump('A' < $a);

// The right operand is initialized first
class D {
    public int $a;
    public function __construct() {
        static $id = 0;
        $this->a = ++$id;
    }
}

$reflector = new ReflectionClass(D::class);

$a = $reflector->newLazyGhost(function ($obj) {
    $obj->__construct();
});

$b = $reflector->newLazyProxy(function ($obj) {
    return new D();
});

var_dump($a > $b, $a->a, $b->a);

$a = $reflector->newLazyGhost(function ($obj) {
    $obj->__construct();
});

$b = $reflector->newLazyProxy(function ($obj) {
    return new D();
});

var_dump($a < $b, $a->a, $b->a);
?>
--EXPECT--
string(14) "C::__construct"
string(14) "C::__construct"
bool(false)
string(14) "C::__construct"
string(14) "C::__construct"
bool(true)
bool(true)
bool(false)
int(1)
int(2)
bool(false)
int(4)
int(3)
