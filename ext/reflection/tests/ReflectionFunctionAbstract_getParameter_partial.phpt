--TEST--
ReflectionFunctionAbstract::getParameter() and hasParameter() with partial function application
--FILE--
<?php

class C {
    public function method(int $a, string $b) {}
    public static function staticMethod($a, $b) {}
}

function f(int $a, string $b, $c = 3, ...$rest) {}

function test(string $label, Closure $partial, array $params): void {
    echo "$label\n";
    foreach ([new ReflectionFunction($partial), new ReflectionMethod($partial, '__invoke')] as $r) {
        echo "  ", $r::class, "\n";
        foreach ($params as $param) {
            echo "    ", var_export($param, true), ": ", var_export($r->hasParameter($param), true), ", ";
            try {
                $p = $r->getParameter($param);
                echo $p->getPosition(), " $", $p->getName(), "\n";
            } catch (Throwable $e) {
                echo $e::class, ': ', $e->getMessage(), "\n";
            }
        }
    }
}

test('Bound parameter is removed', f(1, ?, ...), ['a', 'b', 'c', 'rest', 0, 2, 3]);
test('Named placeholders are reordered', f(b: ?, a: ?), ['a', 'b', 0, 1]);
test('Placeholders for a variadic', f(1, 'x', 3, ?, ?), ['rest', 'rest0', 'rest1', 1, 2]);
test('Instance method', (new C)->method(1, ?), ['a', 'b', 0, 1]);
test('Static method', C::staticMethod(?, 2), ['a', 'b', 0, 1]);
test('Internal function', str_replace('a', ?, ?), ['search', 'subject', 0, 2]);
test('No parameters left', strlen('x', ...), ['string', 0]);

?>
--EXPECTF--
Bound parameter is removed
  ReflectionFunction
    'a': false, ReflectionException: Function {closure:pfa:%s:%d}() has no parameter $a
    'b': true, 0 $b
    'c': true, 1 $c
    'rest': true, 2 $rest
    0: true, 0 $b
    2: true, 2 $rest
    3: false, ReflectionException: Function {closure:pfa:%s:%d}() has no parameter at offset 3
  ReflectionMethod
    'a': false, ReflectionException: Method Closure::__invoke() has no parameter $a
    'b': true, 0 $b
    'c': true, 1 $c
    'rest': true, 2 $rest
    0: true, 0 $b
    2: true, 2 $rest
    3: false, ReflectionException: Method Closure::__invoke() has no parameter at offset 3
Named placeholders are reordered
  ReflectionFunction
    'a': true, 1 $a
    'b': true, 0 $b
    0: true, 0 $b
    1: true, 1 $a
  ReflectionMethod
    'a': true, 1 $a
    'b': true, 0 $b
    0: true, 0 $b
    1: true, 1 $a
Placeholders for a variadic
  ReflectionFunction
    'rest': false, ReflectionException: Function {closure:pfa:%s:%d}() has no parameter $rest
    'rest0': true, 0 $rest0
    'rest1': true, 1 $rest1
    1: true, 1 $rest1
    2: false, ReflectionException: Function {closure:pfa:%s:%d}() has no parameter at offset 2
  ReflectionMethod
    'rest': false, ReflectionException: Method Closure::__invoke() has no parameter $rest
    'rest0': true, 0 $rest0
    'rest1': true, 1 $rest1
    1: true, 1 $rest1
    2: false, ReflectionException: Method Closure::__invoke() has no parameter at offset 2
Instance method
  ReflectionFunction
    'a': false, ReflectionException: Function {closure:pfa:%s:%d}() has no parameter $a
    'b': true, 0 $b
    0: true, 0 $b
    1: false, ReflectionException: Function {closure:pfa:%s:%d}() has no parameter at offset 1
  ReflectionMethod
    'a': false, ReflectionException: Method Closure::__invoke() has no parameter $a
    'b': true, 0 $b
    0: true, 0 $b
    1: false, ReflectionException: Method Closure::__invoke() has no parameter at offset 1
Static method
  ReflectionFunction
    'a': true, 0 $a
    'b': false, ReflectionException: Function {closure:pfa:%s:%d}() has no parameter $b
    0: true, 0 $a
    1: false, ReflectionException: Function {closure:pfa:%s:%d}() has no parameter at offset 1
  ReflectionMethod
    'a': true, 0 $a
    'b': false, ReflectionException: Method Closure::__invoke() has no parameter $b
    0: true, 0 $a
    1: false, ReflectionException: Method Closure::__invoke() has no parameter at offset 1
Internal function
  ReflectionFunction
    'search': false, ReflectionException: Function {closure:pfa:%s:%d}() has no parameter $search
    'subject': true, 1 $subject
    0: true, 0 $replace
    2: false, ReflectionException: Function {closure:pfa:%s:%d}() has no parameter at offset 2
  ReflectionMethod
    'search': false, ReflectionException: Method Closure::__invoke() has no parameter $search
    'subject': true, 1 $subject
    0: true, 0 $replace
    2: false, ReflectionException: Method Closure::__invoke() has no parameter at offset 2
No parameters left
  ReflectionFunction
    'string': false, ReflectionException: Function {closure:pfa:%s:%d}() has no parameters
    0: false, ReflectionException: Function {closure:pfa:%s:%d}() has no parameters
  ReflectionMethod
    'string': false, ReflectionException: Method Closure::__invoke() has no parameters
    0: false, ReflectionException: Method Closure::__invoke() has no parameters
