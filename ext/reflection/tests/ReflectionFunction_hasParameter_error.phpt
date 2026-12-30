--TEST--
ReflectionFunction::hasParameter() errors
--FILE--
<?php
function foo(string $bar) {}

$function = new ReflectionFunction('sort');

try {
    var_dump($function->hasParameter(-1));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($function->hasParameter(''));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($function->hasParameter("array\0baz"));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

$function = new ReflectionFunction('foo');

try {
    var_dump($function->hasParameter(-1));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($function->hasParameter(''));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($function->hasParameter("bar\0baz"));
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
