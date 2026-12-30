--TEST--
ReflectionFunctionAbstract::getParameter() and hasParameter() treat numeric strings as names, like ReflectionParameter
--FILE--
<?php
function foo(int $a) {}

$function = new ReflectionFunction('foo');
var_dump($function->hasParameter(0));
var_dump($function->hasParameter('0'));

try {
    $function->getParameter('0');
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    new ReflectionParameter('foo', '0');
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}
?>
--EXPECT--
bool(true)
bool(false)
ReflectionException: Function foo() has no parameter $0
ReflectionException: The parameter specified by its name could not be found
