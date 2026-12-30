--TEST--
ReflectionFunction::getParameter() errors
--FILE--
<?php
$function = new ReflectionFunction('sort');
function foo(string $bar) {}
function noParams() {}

try {
    var_dump($function->getParameter('Array'));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($function->getParameter(-1));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($function->getParameter(3));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

$function = new ReflectionFunction('foo');

try {
    var_dump($function->getParameter('Bar'));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($function->getParameter(-1));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($function->getParameter(1));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

$function = new ReflectionFunction('noParams');

try {
    var_dump($function->getParameter(1));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
ReflectionException: Function sort() has no parameter $Array
ValueError: ReflectionFunctionAbstract::getParameter(): Argument #1 ($param) must be greater than or equal to 0
ReflectionException: Function sort() has no parameter at offset 3
ReflectionException: Function foo() has no parameter $Bar
ValueError: ReflectionFunctionAbstract::getParameter(): Argument #1 ($param) must be greater than or equal to 0
ReflectionException: Function foo() has no parameter at offset 1
ReflectionException: Function noParams() has no parameters
