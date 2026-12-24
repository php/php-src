--TEST--
GH-26477 (Generator is accessed by the destructor of a value that could not be yielded)
--FILE--
<?php

class D {
    function __destruct() {
        global $gen;
        foreach (['key', 'current'] as $method) {
            try {
                var_dump($gen->$method());
            } catch (Error $e) {
                echo $method, ": ", $e->getMessage(), "\n";
            }
        }
    }
}

function gen() {
    yield PHP_INT_MAX => 'a';
    yield str_repeat('k', 20) => 'b';
    try {
        yield new D;
    } catch (Error $e) {
        echo $e->getMessage(), "\n";
    }
    yield 'x' => 'c';
}

$gen = gen();
$gen->next();
$gen->next();
var_dump($gen->key(), $gen->current());

?>
--EXPECT--
key: Cannot resume an already running generator
current: Cannot resume an already running generator
Cannot yield value as the next key is already occupied
string(1) "x"
string(1) "c"
