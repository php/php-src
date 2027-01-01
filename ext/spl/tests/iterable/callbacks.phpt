--TEST--
iterable\*: callbacks get ($value, $key) and are called in coercive mode
--FILE--
<?php
declare(strict_types=1);

use function iterable\{map, filter, reduce, any, all, collect};

echo "-- arguments\n";
$log = function (...$args) { echo json_encode($args), "\n"; return true; };
collect(map(['k' => 'v'], $log));
collect(filter(['k' => 'v'], $log));
any(['k' => 'v'], $log);
all(['k' => 'v'], $log);
reduce(['k' => 'v'], $log, 'carry');
reduce(['k' => 'v'], $log);

echo "-- undeclared arguments can be read\n";
collect(map(['k' => 'v'], function () { echo json_encode(func_get_args()), func_num_args(), "\n"; }));
collect(map(['k' => 'v'], function ($v) { echo func_get_arg(1), "\n"; }));
reduce(['k' => 'v'], function ($c, $v) { echo json_encode(\func_get_args()), "\n"; });

echo "-- coercive in strict files\n";
var_dump(collect(map(['1'], fn(int $x) => $x)));
foreach (map(['1'], fn(int $x) => $x) as $v) var_dump($v);
var_dump(collect(filter(['1'], fn(int $x) => is_int($x))));
var_dump(any(['1'], fn(int $x) => is_int($x)), all(['1'], fn(int $x) => is_int($x)));
var_dump(reduce(['1'], fn(int $c, int $x) => $c + $x, '2'));
$f = map(...);
foreach ($f(['1'], fn(int $x) => $x) as $v) var_dump($v);

echo "-- kinds of callables\n";
class C {
    public function __call($n, $a) { return "$n(" . implode(',', $a) . ')'; }
    public static function __callStatic($n, $a) { return "$n(" . implode(',', $a) . ')'; }
    public static function st($v, $k) { return "st$k$v"; }
    public function __invoke($v) { return "inv$v"; }
}
echo json_encode(collect(map([1, 2], [new C, 'magic']))), "\n";
echo json_encode(collect(map([1, 2], 'C::magicStatic'))), "\n";
echo json_encode(collect(map([1, 2], 'C::st'))), "\n";
echo json_encode(collect(map([1, 2], new C))), "\n";
echo json_encode(collect(map([1, 2], 'max'))), "\n";
echo json_encode(any([1, 2], [new C, 'magic'])), json_encode(all([1, 2], [new C, 'magic'])), json_encode(reduce([1, 2], [new C, 'magic'])), "\n";
echo json_encode(collect(filter([1, 2], [new C, 'magic']))), "\n";

echo "-- like array_find(), internal functions reject extra arguments\n";
try {
    collect(map(['a'], strlen(...)));
} catch (ArgumentCountError $e) {
    echo $e->getMessage(), "\n";
}

echo "-- returned references are dereferenced\n";
$x = 1;
$r = collect(map([1], function &() use (&$x) { return $x; }));
$x = 2;
var_dump($r);

echo "-- the carry is not copied\n";
var_dump(\count(reduce(\range(1, 1000), function (array $c, $v) { $c[] = $v; return $c; }, [])));
?>
--EXPECT--
-- arguments
["v","k"]
["v","k"]
["v","k"]
["v","k"]
["carry","v","k"]
[null,"v","k"]
-- undeclared arguments can be read
["v","k"]2
k
[null,"v","k"]
-- coercive in strict files
array(1) {
  [0]=>
  int(1)
}
int(1)
array(1) {
  [0]=>
  string(1) "1"
}
bool(true)
bool(true)
int(3)
int(1)
-- kinds of callables
["magic(1,0)","magic(2,1)"]
["magicStatic(1,0)","magicStatic(2,1)"]
["st01","st12"]
["inv1","inv2"]
[1,2]
truetrue"magic(magic(,1,0),2,1)"
[1,2]
-- like array_find(), internal functions reject extra arguments
strlen() expects exactly 1 argument, 2 given
-- returned references are dereferenced
array(1) {
  [0]=>
  int(1)
}
-- the carry is not copied
int(1000)
