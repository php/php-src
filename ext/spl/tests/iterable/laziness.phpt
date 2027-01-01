--TEST--
iterable\*: calls made to the source
--FILE--
<?php
use function iterable\{map, filter, take, skip, chunk, concat, zip, range, reduce, any, all, first, first_key, count, collect};

class It implements Iterator {
    private $i = 0;
    public function __construct(private int $n = 3, private string $name = '') {}
    private function log($m) { echo ' ', $this->name, $m; }
    public function rewind(): void { $this->log('rewind'); $this->i = 0; }
    public function valid(): bool { $this->log('valid'); return $this->i < $this->n; }
    public function current(): mixed { $this->log('current'); return $this->i; }
    public function key(): mixed { $this->log('key'); return "k$this->i"; }
    public function next(): void { $this->log('next'); $this->i++; }
}

function run(string $name, Closure $f) {
    echo "$name:";
    $f();
    echo "\n";
}
$consume = function (iterable $it) { foreach ($it as $_) { echo ' |'; } };

run('not used', fn() => [map(new It, fn() => 1), take(new It, 1), zip(new It), concat(new It), chunk(new It, 1)]);
run('map', fn() => $consume(map(new It(2), fn($v) => $v)));
run('filter', fn() => $consume(filter(new It(3), fn($v) => $v == 1)));
run('take 0', fn() => $consume(take(new It, 0)));
run('take 2', fn() => $consume(take(new It, 2)));
run('skip 1', fn() => $consume(skip(new It(2), 1)));
run('skip 5', fn() => $consume(skip(new It(2), 5)));
run('chunk', fn() => $consume(chunk(new It(3), 2)));
run('chunk exact', fn() => $consume(chunk(new It(2), 2)));
run('concat', fn() => $consume(concat(new It(1, 'a.'), new It(1, 'b.'))));
run('zip', fn() => $consume(zip(new It(2, 'a.'), new It(1, 'b.'))));
run('reduce', fn() => reduce(new It(1), fn($c, $v) => $v));
run('any', fn() => any(new It(3), fn($v) => $v == 0));
run('all', fn() => all(new It(3), fn($v) => $v != 0));
run('first', fn() => first(new It));
run('first_key', fn() => first_key(new It));
run('count', fn() => count(new It(1)));
run('collect', fn() => collect(new It(1)));
run('collect keys', fn() => collect(new It(1), true));

echo "-- a pipeline handles one entry at a time\n";
$r = range(1)
    |> map(?, function ($v) { echo " map$v"; return $v; })
    |> filter(?, function ($v) { echo " filter$v"; return $v % 2 == 0; })
    |> take(?, 2)
    |> collect(...);
echo "\n", json_encode($r), "\n";

echo "-- a generator stays at the entry that decided the result\n";
function gen() { try { yield 1; yield 2; yield 3; } finally { echo "closed\n"; } }
$g = gen();
var_dump(any($g, fn($v) => $v == 2), $g->current());
foreach (['first' => first(...), 'map' => fn($g) => collect(map($g, fn($v) => $v))] as $n => $f) {
    try {
        $f($g);
    } catch (Exception $e) {
        echo $n, ': ', $e->getMessage(), "\n";
    }
}
unset($g, $e);

echo "-- the result can be iterated once\n";
$m = map([1], fn($v) => $v);
foreach ($m as $_);
try {
    foreach ($m as $_);
} catch (Exception $e) {
    echo $e->getMessage(), "\n";
}
echo "-- leaving the loop releases the source\n";
foreach (map(gen(), fn($v) => $v) as $v) { break; }
echo "done\n";
?>
--EXPECT--
not used:
map: rewind valid current key | next valid current key | next valid
filter: rewind valid current key next valid current key | next valid current key next valid
take 0:
take 2: rewind valid current key | next valid current key |
skip 1: rewind valid next valid current key | next valid
skip 5: rewind valid next valid next valid
chunk: rewind valid current next valid current | next valid current next valid |
chunk exact: rewind valid current next valid current | next valid
concat: a.rewind a.valid a.current a.key | a.next a.valid b.rewind b.valid b.current b.key | b.next b.valid
zip: a.rewind a.valid a.current b.rewind b.valid b.current | a.next a.valid a.current b.next b.valid
reduce: rewind valid current key next valid
any: rewind valid current key
all: rewind valid current key
first: rewind valid current
first_key: rewind valid key
count: rewind valid next valid
collect: rewind valid current next valid
collect keys: rewind valid current key next valid
-- a pipeline handles one entry at a time
 map1 filter1 map2 filter2 map3 filter3 map4 filter4
[2,4]
-- a generator stays at the entry that decided the result
bool(true)
int(2)
first: Cannot rewind a generator that was already run
map: Cannot rewind a generator that was already run
closed
-- the result can be iterated once
Cannot traverse an already closed generator
-- leaving the loop releases the source
closed
done
