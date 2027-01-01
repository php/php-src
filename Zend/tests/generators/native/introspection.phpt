--TEST--
Stack traces, var_dump() and ReflectionGenerator for a native generator
--EXTENSIONS--
zend_test
--FILE--
<?php
function thrower($v) { throw new Exception("boom"); }
function consume($g) { foreach ($g as $v) {} }
try { consume(zend_test_native_generator_map([1], "thrower")); } catch (Exception $e) { echo $e->getTraceAsString(), "\n"; }
$g = zend_test_native_generator_map([1,2], function ($v) { debug_print_backtrace(); return $v; });
$g->current();
var_dump($g);
$r = new ReflectionGenerator($g);
var_dump($r->getFunction()->getName(), $r->getThis(), $r->isClosed(), $r->getExecutingGenerator() === $g);
var_dump(array_map(fn ($f) => [$f["function"], count($f["args"])], $r->getTrace()));
try { $r->getExecutingLine(); } catch (ReflectionException $e) { echo $e->getMessage(), "\n"; }
try { $r->getExecutingFile(); } catch (ReflectionException $e) { echo $e->getMessage(), "\n"; }
$f = zend_test_native_generator_map(...);
$g = $f(["x" => 1], fn ($v) => $v + 1);
unset($f);
gc_collect_cycles();
var_dump(iterator_to_array($g));
var_dump((new ReflectionGenerator(zend_test_native_generator_map([1], "strlen")))->getFunction()->getName());
try { new Generator; } catch (Error $e) { echo $e->getMessage(), "\n"; }
try { clone $g; } catch (Error $e) { echo $e->getMessage(), "\n"; }
?>
--EXPECTF--
#0 [internal function]: thrower(1, 0)
#1 %s(3): zend_test_native_generator_map(Array, 'thrower')
#2 %s(4): consume(Object(Generator))
#3 {main}
#0 [internal function]: {closure:%s:5}(1, 0)
#1 [internal function]: zend_test_native_generator_map(Array, Object(Closure))
#2 %s(6): Generator->current()
object(Generator)#%d (1) {
  ["function"]=>
  string(30) "zend_test_native_generator_map"
}
string(30) "zend_test_native_generator_map"
NULL
bool(false)
bool(true)
array(1) {
  [0]=>
  array(2) {
    [0]=>
    string(30) "zend_test_native_generator_map"
    [1]=>
    int(2)
  }
}
Cannot fetch information from a generator that is implemented internally
Cannot fetch information from a generator that is implemented internally
array(1) {
  ["x"]=>
  int(2)
}
string(30) "zend_test_native_generator_map"
The "Generator" class is reserved for internal use and cannot be manually instantiated
Trying to clone an uncloneable object of class Generator
