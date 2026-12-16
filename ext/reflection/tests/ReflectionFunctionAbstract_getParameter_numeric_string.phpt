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
} catch (ReflectionException $e) {
    echo $e->getMessage(), PHP_EOL;
}

try {
    new ReflectionParameter('foo', '0');
} catch (ReflectionException $e) {
    echo $e->getMessage(), PHP_EOL;
}
?>
--EXPECT--
bool(true)
bool(false)
Function foo() has no parameter $0
The parameter specified by its name could not be found
