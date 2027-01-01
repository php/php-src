--TEST--
iterable\*: callbacks that use the iterators they are called by, GC and fibers
--FILE--
<?php
use function iterable\{map, filter, take, concat, zip, chunk, range, reduce, any, count, collect};

echo "-- using the running iterator\n";
$m = map([1, 2], function ($v) use (&$m) { return $m->current(); });
try {
    collect($m);
} catch (Error $e) {
    echo $e->getMessage(), "\n";
}
unset($m);

echo "-- advancing the source\n";
function gen() { foreach (['a', 'b', 'c', 'd', 'e'] as $v) yield str_repeat($v, 3); }
$g = gen();
echo json_encode(collect(map($g, function ($v) use ($g) { $g->next(); return $v; }))), "\n";
$g = gen();
echo json_encode(reduce($g, function ($c, $v) use ($g) { $g->next(); return $c . $v; })), "\n";
$g = gen();
echo json_encode(collect(zip($g, $g))), "\n";

echo "-- releasing the iterator\n";
$m = map(gen(), function ($v) use (&$m) { $m = null; return $v; });
foreach ($m as $v) echo $v, ' ';
echo "\n";

echo "-- yield from\n";
function outer() { yield from map([1, 2], fn($v) => $v * 2); yield from take(range(), 2); }
foreach (outer() as $k => $v) echo "$k=>$v ";
echo "\n";
echo json_encode(collect(map(outer(), fn($v) => $v))), "\n";

echo "-- cycles\n";
class Node { public $it; public $x; public function __destruct() { echo get_class($this), ' freed ', $this->x, "\n"; } }
foreach (['map', 'filter', 'take', 'concat', 'zip', 'chunk'] as $f) {
    $n = new Node;
    $n->x = $f;
    $source = [$n, $n];
    $n->it = match ($f) {
        'map', 'filter' => ("iterable\\$f")($source, function ($v) use ($n) { return $v; }),
        'take', 'chunk' => ("iterable\\$f")($source, 1),
        default => ("iterable\\$f")([1], $source),
    };
    $n->it->current();
    unset($n, $source);
    gc_collect_cycles();
}

echo "-- fibers\n";
$fiber = new Fiber(function () {
    return reduce(map(gen(), fn($v) => Fiber::suspend($v)), fn($c, $v) => $c . $v);
});
$v = $fiber->start();
while (!$fiber->isTerminated()) $v = $fiber->resume(strtoupper($v));
echo $fiber->getReturn(), "\n";
$fiber = new Fiber(function () { try { collect(map(gen(), fn($v) => Fiber::suspend($v))); } finally { echo "unwound\n"; } });
$fiber->start();
unset($fiber);
gc_collect_cycles();

echo "-- deep chain\n";
$it = range(1, 3);
for ($i = 0; $i < 500; $i++) $it = map($it, fn($v) => $v + 1);
echo json_encode(collect($it)), "\n";
?>
--EXPECT--
-- using the running iterator
Cannot resume an already running generator
-- advancing the source
["aaa","ccc","eee"]
"aaaccceee"
[["aaa","aaa"],["bbb","ccc"],["ddd","eee"]]
-- releasing the iterator
aaa bbb ccc ddd eee 
-- yield from
0=>2 1=>4 0=>0 1=>1 
[2,4,0,1]
-- cycles
Node freed map
Node freed filter
Node freed take
Node freed concat
Node freed zip
Node freed chunk
-- fibers
AAABBBCCCDDDEEE
unwound
-- deep chain
[501,502,503]
