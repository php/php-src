--TEST--
ReflectionMethod::hasParameter() errors
--FILE--
<?php
class C {
    public function foo(string $bar) {}
}

$method = new ReflectionMethod('WeakReference', 'create');

try {
    var_dump($method->hasParameter(-1));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($method->hasParameter(''));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($method->hasParameter("object\0baz"));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

$method = new ReflectionMethod('C', 'foo');

try {
    var_dump($method->hasParameter(-1));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($method->hasParameter(''));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($method->hasParameter("bar\0baz"));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}
?>
--EXPECT--
ValueError: ReflectionFunctionAbstract::hasParameter(): Argument #1 ($param) must be greater than or equal to 0
ValueError: ReflectionFunctionAbstract::hasParameter(): Argument #1 ($param) must not be empty
ValueError: ReflectionFunctionAbstract::hasParameter(): Argument #1 ($param) must not contain any null bytes
ValueError: ReflectionFunctionAbstract::hasParameter(): Argument #1 ($param) must be greater than or equal to 0
ValueError: ReflectionFunctionAbstract::hasParameter(): Argument #1 ($param) must not be empty
ValueError: ReflectionFunctionAbstract::hasParameter(): Argument #1 ($param) must not contain any null bytes
