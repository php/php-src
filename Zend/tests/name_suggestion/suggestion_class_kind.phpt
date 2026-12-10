--TEST--
Levenshtein suggestion for a missing interface or trait only names an interface or trait
--FILE--
<?php
interface Shippable {}
class Shipable {}
trait Loggable {}

function test(string $code) {
    try { eval($code); } catch (Error $e) { echo $e::class, ': ', $e->getMessage(), "\n"; }
}

// Any kind of class can satisfy a plain class lookup
test('new Shipablee;');

// The closer class is skipped for an interface
test('class A implements Shipablee {}');
test('class B { use Shipablee; }');

test('class C implements Logable {}');
test('class D { use Logable; }');

test('class E implements ArrayObjekt {}');
test('class F { use Countablee; }');
?>
--EXPECT--
Error: Class "Shipablee" not found (did you mean "Shipable"?)
Error: Interface "Shipablee" not found (did you mean "Shippable"?)
Error: Trait "Shipablee" not found
Error: Interface "Logable" not found
Error: Trait "Logable" not found (did you mean "Loggable"?)
Error: Interface "ArrayObjekt" not found
Error: Trait "Countablee" not found
