--TEST--
ReflectionFunctionAbstract::getParameter() errors describe closures declared in a class as functions
--FILE--
<?php
class C {
    public function method(int $a) {}
    public function closure() { return function (int $a) {}; }
    public function noParams() { return function () {}; }
}

$c = new C;
$functions = [
    new ReflectionFunction($c->closure()),
    new ReflectionFunction($c->noParams()),
    new ReflectionFunction($c->method(...)),
    new ReflectionMethod($c->closure(), '__invoke'),
];

foreach ($functions as $function) {
    foreach (['b', 1] as $param) {
        try {
            $function->getParameter($param);
        } catch (Throwable $e) {
            echo $e::class, ': ', $e->getMessage(), "\n";
        }
    }
}
?>
--EXPECT--
ReflectionException: Function {closure:C::closure():4}() has no parameter $b
ReflectionException: Function {closure:C::closure():4}() has no parameter at offset 1
ReflectionException: Function {closure:C::noParams():5}() has no parameters
ReflectionException: Function {closure:C::noParams():5}() has no parameters
ReflectionException: Method C::method() has no parameter $b
ReflectionException: Method C::method() has no parameter at offset 1
ReflectionException: Method Closure::__invoke() has no parameter $b
ReflectionException: Method Closure::__invoke() has no parameter at offset 1
