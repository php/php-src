--TEST--
ReflectionGenerator with a generator implemented internally
--EXTENSIONS--
zend_test
--FILE--
<?php

var_dump((new ReflectionFunction('zend_test_native_generator_map'))->isGenerator());
var_dump((new ReflectionMethod(_ZendTestClass::class, 'nativeGeneratorMap'))->isGenerator());
var_dump((new ReflectionMethod(ReflectionGenerator::class, 'getExecutingGenerator'))->isGenerator());

function dump_trace(array $trace) {
    foreach ($trace as $i => $frame) {
        printf("#%d %s%s%s(%d args)%s\n", $i, $frame['class'] ?? '', $frame['type'] ?? '', $frame['function'],
            count($frame['args']), isset($frame['line']) ? ' line ' . $frame['line'] : '');
        if (isset($frame['object'])) {
            var_dump($frame['object'] === $GLOBALS['obj']);
        }
    }
}

$obj = new _ZendTestClass();
$gen = $obj->nativeGeneratorMap([1, 2], fn ($v) => $v * 10);
$ref = new ReflectionGenerator($gen);
var_dump($ref->isClosed());
var_dump($ref->getFunction()->class, $ref->getFunction()->name);
var_dump($ref->getThis() === $obj);
var_dump($ref->getExecutingGenerator() === $gen);
dump_trace($ref->getTrace());

var_dump($gen->current());
dump_trace($ref->getTrace());

function outer($inner) {
    yield 0;
    return yield from $inner;
}

$inner = zend_test_native_generator_range(2);
$gen = outer($inner);
$ref = new ReflectionGenerator($gen);
$gen->next();
var_dump($gen->current());
var_dump($ref->getExecutingLine());
var_dump(basename($ref->getExecutingFile()));
var_dump($ref->getExecutingGenerator() === $inner);
dump_trace($ref->getTrace());

$innerRef = new ReflectionGenerator($inner);
var_dump($innerRef->getFunction()->name);
var_dump($innerRef->getThis());
var_dump($innerRef->getExecutingGenerator() === $inner);

while ($gen->valid()) {
    $gen->next();
}
var_dump($ref->isClosed(), $innerRef->isClosed());
var_dump($innerRef->getFunction()->name);

?>
--EXPECT--
bool(true)
bool(true)
bool(false)
bool(false)
string(14) "_ZendTestClass"
string(18) "nativeGeneratorMap"
bool(true)
bool(true)
#0 _ZendTestClass->nativeGeneratorMap(2 args)
bool(true)
int(10)
#0 _ZendTestClass->nativeGeneratorMap(2 args)
bool(true)
int(0)
int(31)
string(32) "ReflectionGenerator_internal.php"
bool(true)
#0 zend_test_native_generator_range(1 args) line 31
#1 outer(1 args)
string(32) "zend_test_native_generator_range"
NULL
bool(true)
bool(true)
bool(true)
string(32) "zend_test_native_generator_range"
