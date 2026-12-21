--TEST--
ReflectionFunctionAbstract::getParameter() and hasParameter() reject invalid arguments, even without parameters
--FILE--
<?php
function foo(string $bar) {}
function noParams() {}

foreach (['foo', 'noParams'] as $name) {
    $function = new ReflectionFunction($name);
    foreach (['hasParameter', 'getParameter'] as $method) {
        foreach (['', "bar\0baz", -1] as $param) {
            try {
                var_dump($function->$method($param));
            } catch (Throwable $e) {
                echo $e::class, ': ', $e->getMessage(), "\n";
            }
        }
    }
}
?>
--EXPECT--
ValueError: ReflectionFunctionAbstract::hasParameter(): Argument #1 ($param) must not be empty
ValueError: ReflectionFunctionAbstract::hasParameter(): Argument #1 ($param) must not contain any null bytes
ValueError: ReflectionFunctionAbstract::hasParameter(): Argument #1 ($param) must be greater than or equal to 0
ValueError: ReflectionFunctionAbstract::getParameter(): Argument #1 ($param) must not be empty
ValueError: ReflectionFunctionAbstract::getParameter(): Argument #1 ($param) must not contain any null bytes
ValueError: ReflectionFunctionAbstract::getParameter(): Argument #1 ($param) must be greater than or equal to 0
ValueError: ReflectionFunctionAbstract::hasParameter(): Argument #1 ($param) must not be empty
ValueError: ReflectionFunctionAbstract::hasParameter(): Argument #1 ($param) must not contain any null bytes
ValueError: ReflectionFunctionAbstract::hasParameter(): Argument #1 ($param) must be greater than or equal to 0
ValueError: ReflectionFunctionAbstract::getParameter(): Argument #1 ($param) must not be empty
ValueError: ReflectionFunctionAbstract::getParameter(): Argument #1 ($param) must not contain any null bytes
ValueError: ReflectionFunctionAbstract::getParameter(): Argument #1 ($param) must be greater than or equal to 0
