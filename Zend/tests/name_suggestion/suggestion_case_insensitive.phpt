--TEST--
Levenshtein suggestion ignores the case of the misspelled name and uses the declared casing
--FILE--
<?php
namespace App;

function myHelper() {}

class MyCalculator {
    public function addItem() {}
    public static function makeNew() {}
}

interface MyContract {}

function test(\Closure $c) {
    try { $c(); } catch (\Error $e) { echo $e::class, ': ', $e->getMessage(), "\n"; }
}

test(fn() => STRLENN('x'));
test(fn() => \StrLenN('x'));
test(fn() => MYHELPR());
test(fn() => \APP\myhelpr());
foreach (['STRLENN', '\StrLenN', 'APP\MYHELPR'] as $f) {
    test(fn() => $f());
}

test(fn() => (new MyCalculator)->ADDITEMM());
test(fn() => MyCalculator::MAKENEWW());

test(fn() => new \ARRAYOBJEKT);
test(fn() => new MYCALCULATR);
foreach (['\CLOSUR', '\app\mycalculatr'] as $c) {
    test(fn() => new $c);
}
test(fn() => eval('class A implements \App\MYCONTRACTT {}'));
?>
--EXPECT--
Error: Call to undefined function App\STRLENN() (did you mean strlen?)
Error: Call to undefined function StrLenN() (did you mean strlen?)
Error: Call to undefined function App\MYHELPR() (did you mean App\myHelper?)
Error: Call to undefined function APP\myhelpr() (did you mean App\myHelper?)
Error: Call to undefined function STRLENN() (did you mean strlen?)
Error: Call to undefined function \StrLenN() (did you mean strlen?)
Error: Call to undefined function APP\MYHELPR() (did you mean App\myHelper?)
Error: Call to undefined method App\MyCalculator::ADDITEMM() (did you mean addItem?)
Error: Call to undefined method App\MyCalculator::MAKENEWW() (did you mean makeNew?)
Error: Class "ARRAYOBJEKT" not found (did you mean "ArrayObject"?)
Error: Class "App\MYCALCULATR" not found (did you mean "App\MyCalculator"?)
Error: Class "\CLOSUR" not found (did you mean "Closure"?)
Error: Class "\app\mycalculatr" not found (did you mean "App\MyCalculator"?)
Error: Interface "App\MYCONTRACTT" not found (did you mean "App\MyContract"?)
