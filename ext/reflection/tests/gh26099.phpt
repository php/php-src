--TEST--
GH-26099 (ReflectionParameter::getType() UAF when a closure's __invoke trampoline outlives the closure)
--CREDITS--
br1p4v3s1
--FILE--
<?php
$fn = eval('class Foo {} return function (Foo $a) {};');
$p = new ReflectionParameter([$fn, '__invoke'], 0);
unset($fn);
var_dump($p->getType()->getName());
?>
--EXPECT--
string(3) "Foo"
