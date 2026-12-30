--TEST--
GH-26477 (Generator auto-keys overflow after yielding PHP_INT_MAX as key)
--FILE--
<?php

function gen() {
    yield PHP_INT_MAX => 'a';
    yield 'b';
}

function gen_catch() {
    yield PHP_INT_MAX => 'a';
    yield str_repeat('k', 2) => 'b';
    try {
        $x = yield str_repeat('c', 2);
    } catch (Error $e) {
        echo $e->getMessage(), "\n";
    }
    yield 1 => 'd';
    try {
        yield new stdClass;
    } catch (Error $e) {
        echo $e->getMessage(), "\n";
    }
}

function gen_last() {
    yield PHP_INT_MAX - 1 => 'a';
    yield 'b';
}

try {
    foreach (gen() as $k => $v) {
        var_dump($k === PHP_INT_MAX, $v);
    }
} catch (Error $e) {
    echo $e->getMessage(), "\n";
}

echo "\n";
$gen = gen_catch();
foreach ($gen as $k => $v) {
    echo $k === PHP_INT_MAX ? 'PHP_INT_MAX' : $k, " => $v\n";
}
var_dump($gen->valid(), $gen->key(), $gen->current());

echo "\n";
foreach (gen_last() as $k => $v) {
    var_dump(PHP_INT_MAX - $k, $v);
}

?>
--EXPECT--
bool(true)
string(1) "a"
Cannot yield value as the next key is already occupied

PHP_INT_MAX => a
kk => b
Cannot yield value as the next key is already occupied
1 => d
Cannot yield value as the next key is already occupied
bool(false)
NULL
NULL

int(1)
string(1) "a"
int(0)
string(1) "b"
