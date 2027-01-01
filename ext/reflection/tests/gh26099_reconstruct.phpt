--TEST--
GH-26099 (ReflectionMethod is fully updated before the old closure is released on re-construct)
--FILE--
<?php
class Foo {
    public function __destruct() {
        global $m;
        var_dump($m->name, $m->getNumberOfParameters());
    }

    public function getClosure() {
        return function (int $a) {};
    }
}

$m = new ReflectionMethod((new Foo)->getClosure(), '__invoke');
$m->__construct('ArrayObject', 'offsetSet');
var_dump($m->class);
?>
--EXPECT--
string(9) "offsetSet"
int(2)
string(11) "ArrayObject"
