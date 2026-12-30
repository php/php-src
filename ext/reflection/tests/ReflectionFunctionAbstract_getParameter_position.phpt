--TEST--
ReflectionFunctionAbstract::getParameter() agrees with getParameters() and ReflectionParameter::getPosition()
--FILE--
<?php
function foo(int $a, $b = 1, ...$rest) {}

class Magic {
    public function __call($name, $args) {}
}

$closure = function (string $x, &...$y) {};

$functions = [
    'user function' => new ReflectionFunction('foo'),
    'internal variadic' => new ReflectionFunction('sprintf'),
    'closure' => new ReflectionFunction($closure),
    'closure __invoke' => new ReflectionMethod($closure, '__invoke'),
    'trampoline' => new ReflectionFunction((new Magic)->missing(...)),
];

foreach ($functions as $label => $function) {
    echo "-- $label\n";
    foreach ($function->getParameters() as $i => $expected) {
        $byPosition = $function->getParameter($i);
        $byName = $function->getParameter($expected->getName());
        var_dump(
            $byPosition->getPosition() === $i
            && $function->hasParameter($i)
            && $function->hasParameter($expected->getName())
            && (string) $byPosition === (string) $expected
            && (string) $byName === (string) $expected
        );
        echo $byName, PHP_EOL;
    }
    var_dump($function->hasParameter($function->getNumberOfParameters()));
}

// The parameter must outlive the reflection object and closure it came from
$parameter = (new ReflectionMethod(function (int $only) {}, '__invoke'))->getParameter('only');
echo $parameter, PHP_EOL;
?>
--EXPECT--
-- user function
bool(true)
Parameter #0 [ <required> int $a ]
bool(true)
Parameter #1 [ <optional> $b = 1 ]
bool(true)
Parameter #2 [ <optional> ...$rest ]
bool(false)
-- internal variadic
bool(true)
Parameter #0 [ <required> string $format ]
bool(true)
Parameter #1 [ <optional> mixed ...$values ]
bool(false)
-- closure
bool(true)
Parameter #0 [ <required> string $x ]
bool(true)
Parameter #1 [ <optional> &...$y ]
bool(false)
-- closure __invoke
bool(true)
Parameter #0 [ <required> string $x ]
bool(true)
Parameter #1 [ <optional> &...$y ]
bool(false)
-- trampoline
bool(true)
Parameter #0 [ <optional> mixed ...$arguments ]
bool(false)
Parameter #0 [ <required> int $only ]
