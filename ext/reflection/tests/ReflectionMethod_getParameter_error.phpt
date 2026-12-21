--TEST--
ReflectionMethod::getParameter() errors
--FILE--
<?php
$method = new ReflectionMethod('WeakReference', 'create');

try {
    var_dump($method->getParameter('Object'));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($method->getParameter(-1));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($method->getParameter(3));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

class C {
    public function foo(string $bar) {}
}

$method = new ReflectionMethod('C', 'foo');

try {
    var_dump($method->getParameter('Bar'));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($method->getParameter(-1));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($method->getParameter(1));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

$method = new ReflectionMethod('WeakReference', 'get');

try {
    var_dump($method->getParameter(1));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}
?>
--EXPECT--
ReflectionException: Method WeakReference::create() has no parameter $Object
ValueError: ReflectionFunctionAbstract::getParameter(): Argument #1 ($param) must be greater than or equal to 0
ReflectionException: Method WeakReference::create() has no parameter at offset 3
ReflectionException: Method C::foo() has no parameter $Bar
ValueError: ReflectionFunctionAbstract::getParameter(): Argument #1 ($param) must be greater than or equal to 0
ReflectionException: Method C::foo() has no parameter at offset 1
ReflectionException: Method WeakReference::get() has no parameters
