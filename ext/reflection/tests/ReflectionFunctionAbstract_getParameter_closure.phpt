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
        } catch (ReflectionException $e) {
            echo $e->getMessage(), PHP_EOL;
        }
    }
}
?>
--EXPECT--
Function {closure:C::closure():4}() has no parameter $b
Function {closure:C::closure():4}() has no parameter at offset 1
Function {closure:C::noParams():5}() has no parameters
Function {closure:C::noParams():5}() has no parameters
Method C::method() has no parameter $b
Method C::method() has no parameter at offset 1
Method Closure::__invoke() has no parameter $b
Method Closure::__invoke() has no parameter at offset 1
