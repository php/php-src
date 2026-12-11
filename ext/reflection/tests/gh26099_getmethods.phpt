--TEST--
GH-26099 (ReflectionParameter::getType() UAF via getmethods of a closure's __invoke)
--CREDITS--
br1p4v3s1
--FILE--
<?php
$fn = eval('class Foo {} return function (Foo $a) {};');
$methods = (new ReflectionObject($fn))->getMethods();
$m = end($methods);
unset($methods);
unset($fn);
var_dump($m->getParameters()[0]->getType()->getName());
?>
--EXPECT--
string(3) "Foo"
