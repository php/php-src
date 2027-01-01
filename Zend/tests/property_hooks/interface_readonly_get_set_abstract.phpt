--TEST--
An explicitly abstract class may defer the write requirement of an interface property
--FILE--
<?php

interface I {
    public int $prop { get; set; }
}

abstract class C implements I {
    public public(set) readonly int $prop;
}

$property = new ReflectionProperty(C::class, 'prop');
var_dump($property->isReadOnly());
var_dump($property->getHook(PropertyHookType::Set)->isAbstract());

?>
--EXPECT--
bool(true)
bool(true)
