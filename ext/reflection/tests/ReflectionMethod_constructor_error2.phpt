--TEST--
ReflectionMethod constructor errors
--CREDITS--
Robin Fernandes <robinf@php.net>
Steve Seear <stevseea@php.net>
--FILE--
<?php

class TestClass
{
    public function foo() {
    }
}


try {
    echo "Too few arguments:\n";
    $methodInfo = new ReflectionMethod();
} catch (Throwable $re) {
    echo "Ok - ", $re::class, ': ', $re->getMessage(), "\n";
}
try {
    echo "\nToo many arguments:\n";
    $methodInfo = new ReflectionMethod("TestClass", "foo", true);
} catch (Throwable $re) {
    echo "Ok - ", $re::class, ': ', $re->getMessage(), "\n";
}


try {
    //invalid class
    $methodInfo = new ReflectionMethod("InvalidClassName", "foo");
} catch (Throwable $re) {
    echo "Ok - ", $re::class, ': ', $re->getMessage(), "\n";
}


try {
    //invalid 1st param
    $methodInfo = new ReflectionMethod([], "foo");
} catch (Throwable $re) {
    echo "Ok - ", $re::class, ': ', $re->getMessage(), "\n";
}

try{
    //invalid 2nd param
    $methodInfo = new ReflectionMethod("TestClass", []);
} catch (Throwable $re) {
    echo "Ok - ", $re::class, ': ', $re->getMessage(), "\n";
}

?>
--EXPECT--
Too few arguments:
Ok - ArgumentCountError: ReflectionMethod::__construct() expects at least 1 argument, 0 given

Too many arguments:
Ok - ArgumentCountError: ReflectionMethod::__construct() expects at most 2 arguments, 3 given
Ok - ReflectionException: Class "InvalidClassName" does not exist
Ok - TypeError: ReflectionMethod::__construct(): Argument #1 ($objectOrMethod) must be of type object|string, array given
Ok - TypeError: ReflectionMethod::__construct(): Argument #2 ($method) must be of type ?string, array given
