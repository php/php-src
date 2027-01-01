--TEST--
GH-26593: Initializer trampoline is not released when the object has no lazy properties
--FILE--
<?php

class NoProps {}

class Props {
    public int $a;
}

class Initializer {
    public function __call($name, $args) {
        echo $name, "\n";
        $args[0]->a = 1;
    }
}

$initializer = [new Initializer(), 'missingMethod'];

$reflector = new ReflectionClass(NoProps::class);

$obj = $reflector->newLazyGhost($initializer);
var_dump($reflector->isUninitializedLazyObject($obj));

$obj = $reflector->newLazyProxy($initializer);
var_dump($reflector->isUninitializedLazyObject($obj));

$obj = new NoProps();
$reflector->resetAsLazyGhost($obj, $initializer);
var_dump($reflector->isUninitializedLazyObject($obj));

$reflector->resetAsLazyProxy($obj, $initializer);
var_dump($reflector->isUninitializedLazyObject($obj));

// The initializer is still used when there is something to initialize
$reflector = new ReflectionClass(Props::class);
$obj = $reflector->newLazyGhost($initializer);
var_dump($reflector->isUninitializedLazyObject($obj));
var_dump($obj->a);

?>
--EXPECT--
bool(false)
bool(false)
bool(false)
bool(false)
bool(true)
missingMethod
int(1)
