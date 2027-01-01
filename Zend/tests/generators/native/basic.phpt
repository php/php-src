--TEST--
Native generator: keys, return value, methods and arguments
--EXTENSIONS--
zend_test
--FILE--
<?php
echo "-- auto keys and return value\n";
$gen = zend_test_native_generator_range(3, "done");
foreach ($gen as $k => $v) { echo "$k => $v\n"; }
var_dump($gen->getReturn());

echo "-- return value through yield from\n";
$outer = (function () { $r = yield from zend_test_native_generator_range(2, ["r"]); var_dump($r); })();
foreach ($outer as $k => $v) { echo "$k => $v\n"; }

echo "-- empty\n";
$gen = zend_test_native_generator_range(0);
var_dump($gen->valid(), $gen->current(), $gen->key(), $gen->getReturn());

echo "-- cycle through the return value is collected\n";
$o = new stdClass;
$o->gen = zend_test_native_generator_range(1, $o);
$weak = WeakReference::create($o);
unset($o);
var_dump($weak->get() === null);
gc_collect_cycles();
var_dump($weak->get() === null);

echo "-- method\n";
class Test extends _ZendTestClass {
    public function __destruct() { echo "destruct\n"; }
}
$obj = new Test;
$gen = $obj->nativeGeneratorMap([1, 2], function ($v) {
    if ($v === 2) { echo (new Exception)->getTraceAsString(), "\n"; }
    return $v * 10;
});
$r = new ReflectionGenerator($gen);
var_dump($r->getThis() === $obj, $r->getFunction()->class, $r->getFunction()->name);
unset($obj, $r);
echo "object is kept alive\n";
foreach ($gen as $v) { echo $v, "\n"; }
echo "generator finished\n";
unset($gen);
echo "end\n";

echo "-- arguments in the stack trace\n";
function thrower() { throw new Exception("boom"); }
try {
    foreach (zend_test_native_generator_map(["a" => 1], "thrower") as $v) {}
} catch (Exception $e) {
    echo $e->getTraceAsString(), "\n";
}

echo "-- an explicit integer key moves the auto-increment key\n";
foreach (zend_test_native_generator_range(3, null, 10) as $k => $v) { echo "$k => $v\n"; }

echo "-- ReflectionFunction::isGenerator()\n";
var_dump((new ReflectionFunction("zend_test_native_generator_range"))->isGenerator());
var_dump((new ReflectionMethod("_ZendTestClass", "nativeGeneratorMap"))->isGenerator());
?>
--EXPECTF--
-- auto keys and return value
0 => 0
1 => 1
2 => 2
string(4) "done"
-- return value through yield from
0 => 0
1 => 1
array(1) {
  [0]=>
  string(1) "r"
}
-- empty
bool(false)
NULL
NULL
NULL
-- cycle through the return value is collected
bool(false)
bool(true)
-- method
bool(true)
string(14) "_ZendTestClass"
string(18) "nativeGeneratorMap"
object is kept alive
10
#0 [internal function]: {closure:%s:29}(2, 1)
#1 %s(37): _ZendTestClass->nativeGeneratorMap(Array, Object(Closure))
#2 {main}
20
destruct
generator finished
end
-- arguments in the stack trace
#0 [internal function]: thrower(1, 'a')
#1 %s(45): zend_test_native_generator_map(Array, 'thrower')
#2 {main}
-- an explicit integer key moves the auto-increment key
10 => 0
11 => 1
12 => 2
-- ReflectionFunction::isGenerator()
bool(true)
bool(true)
