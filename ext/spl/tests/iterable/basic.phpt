--TEST--
iterable\*: results for arrays and Traversables
--FILE--
<?php
use function iterable\{map, filter, take, skip, chunk, concat, zip, range, reduce, any, all, first, first_key, count, collect};

function gen() {
    yield 'a' => 1;
    yield 'b' => 2;
    yield 'a' => 3;
}

class Agg implements IteratorAggregate {
    public function getIterator(): Iterator { return gen(); }
}

$sources = [
    'array' => fn() => ['a' => 1, 'b' => 2, 'c' => 3],
    'packed with hole' => function () { $a = [0, 1, 2, 3]; unset($a[0]); return $a; },
    'generator' => gen(...),
    'ArrayIterator' => fn() => new ArrayIterator(['a' => 1, 'b' => 2, 'c' => 3]),
    'IteratorAggregate' => fn() => new Agg,
    'native generator' => fn() => map(gen(), fn($v) => $v),
    'empty' => fn() => [],
];

function show(iterable $it): string {
    $out = [];
    foreach ($it as $k => $v) {
        $out[] = json_encode($k) . '=>' . json_encode($v);
    }
    return '[' . implode(', ', $out) . ']';
}

foreach ($sources as $name => $s) {
    echo "== $name\n";
    echo 'map       ', show(map($s(), fn($v, $k) => "$k$v")), "\n";
    echo 'filter    ', show(filter($s(), fn($v, $k) => $v !== 2 && $k !== 'x')), "\n";
    echo 'take      ', show(take($s(), 2)), ' ', show(take($s(), 0)), ' ', show(take($s(), 10)), "\n";
    echo 'skip      ', show(skip($s(), 2)), ' ', show(skip($s(), 0)), ' ', show(skip($s(), 10)), "\n";
    echo 'chunk     ', show(chunk($s(), 2)), ' ', show(chunk($s(), 3)), "\n";
    echo 'concat    ', show(concat($s(), $s())), "\n";
    echo 'zip       ', show(zip(range(), $s())), ' ', show(zip($s(), [1])), "\n";
    echo 'reduce    ', json_encode(reduce($s(), fn($c, $v, $k) => "$c$k$v")), ' ', json_encode(reduce($s(), fn($c, $v) => $c + $v, 10)), "\n";
    echo 'any/all   ', json_encode([any($s(), fn($v) => $v > 2), all($s(), fn($v) => $v > 2), any($s(), fn($v, $k) => $k === 'z'), all($s(), fn($v, $k) => $v > 0)]), "\n";
    echo 'first     ', json_encode([first($s()), first_key($s())]), "\n";
    echo 'count     ', json_encode(count($s())), "\n";
    echo 'collect   ', json_encode(collect($s())), ' ', json_encode(collect($s(), true)), ' ', json_encode(collect($s(), preserve_keys: false)), "\n";
}

echo "== no arguments\n";
var_dump(show(concat()), show(zip()));
?>
--EXPECT--
== array
map       ["a"=>"a1", "b"=>"b2", "c"=>"c3"]
filter    ["a"=>1, "c"=>3]
take      ["a"=>1, "b"=>2] [] ["a"=>1, "b"=>2, "c"=>3]
skip      ["c"=>3] ["a"=>1, "b"=>2, "c"=>3] []
chunk     [0=>[1,2], 1=>[3]] [0=>[1,2,3]]
concat    ["a"=>1, "b"=>2, "c"=>3, "a"=>1, "b"=>2, "c"=>3]
zip       [0=>[0,1], 1=>[1,2], 2=>[2,3]] [0=>[1,1]]
reduce    "a1b2c3" 16
any/all   [true,false,false,true]
first     [1,"a"]
count     3
collect   [1,2,3] {"a":1,"b":2,"c":3} [1,2,3]
== packed with hole
map       [1=>"11", 2=>"22", 3=>"33"]
filter    [1=>1, 3=>3]
take      [1=>1, 2=>2] [] [1=>1, 2=>2, 3=>3]
skip      [3=>3] [1=>1, 2=>2, 3=>3] []
chunk     [0=>[1,2], 1=>[3]] [0=>[1,2,3]]
concat    [1=>1, 2=>2, 3=>3, 1=>1, 2=>2, 3=>3]
zip       [0=>[0,1], 1=>[1,2], 2=>[2,3]] [0=>[1,1]]
reduce    "112233" 16
any/all   [true,false,false,true]
first     [1,1]
count     3
collect   [1,2,3] {"1":1,"2":2,"3":3} [1,2,3]
== generator
map       ["a"=>"a1", "b"=>"b2", "a"=>"a3"]
filter    ["a"=>1, "a"=>3]
take      ["a"=>1, "b"=>2] [] ["a"=>1, "b"=>2, "a"=>3]
skip      ["a"=>3] ["a"=>1, "b"=>2, "a"=>3] []
chunk     [0=>[1,2], 1=>[3]] [0=>[1,2,3]]
concat    ["a"=>1, "b"=>2, "a"=>3, "a"=>1, "b"=>2, "a"=>3]
zip       [0=>[0,1], 1=>[1,2], 2=>[2,3]] [0=>[1,1]]
reduce    "a1b2a3" 16
any/all   [true,false,false,true]
first     [1,"a"]
count     3
collect   [1,2,3] {"a":3,"b":2} [1,2,3]
== ArrayIterator
map       ["a"=>"a1", "b"=>"b2", "c"=>"c3"]
filter    ["a"=>1, "c"=>3]
take      ["a"=>1, "b"=>2] [] ["a"=>1, "b"=>2, "c"=>3]
skip      ["c"=>3] ["a"=>1, "b"=>2, "c"=>3] []
chunk     [0=>[1,2], 1=>[3]] [0=>[1,2,3]]
concat    ["a"=>1, "b"=>2, "c"=>3, "a"=>1, "b"=>2, "c"=>3]
zip       [0=>[0,1], 1=>[1,2], 2=>[2,3]] [0=>[1,1]]
reduce    "a1b2c3" 16
any/all   [true,false,false,true]
first     [1,"a"]
count     3
collect   [1,2,3] {"a":1,"b":2,"c":3} [1,2,3]
== IteratorAggregate
map       ["a"=>"a1", "b"=>"b2", "a"=>"a3"]
filter    ["a"=>1, "a"=>3]
take      ["a"=>1, "b"=>2] [] ["a"=>1, "b"=>2, "a"=>3]
skip      ["a"=>3] ["a"=>1, "b"=>2, "a"=>3] []
chunk     [0=>[1,2], 1=>[3]] [0=>[1,2,3]]
concat    ["a"=>1, "b"=>2, "a"=>3, "a"=>1, "b"=>2, "a"=>3]
zip       [0=>[0,1], 1=>[1,2], 2=>[2,3]] [0=>[1,1]]
reduce    "a1b2a3" 16
any/all   [true,false,false,true]
first     [1,"a"]
count     3
collect   [1,2,3] {"a":3,"b":2} [1,2,3]
== native generator
map       ["a"=>"a1", "b"=>"b2", "a"=>"a3"]
filter    ["a"=>1, "a"=>3]
take      ["a"=>1, "b"=>2] [] ["a"=>1, "b"=>2, "a"=>3]
skip      ["a"=>3] ["a"=>1, "b"=>2, "a"=>3] []
chunk     [0=>[1,2], 1=>[3]] [0=>[1,2,3]]
concat    ["a"=>1, "b"=>2, "a"=>3, "a"=>1, "b"=>2, "a"=>3]
zip       [0=>[0,1], 1=>[1,2], 2=>[2,3]] [0=>[1,1]]
reduce    "a1b2a3" 16
any/all   [true,false,false,true]
first     [1,"a"]
count     3
collect   [1,2,3] {"a":3,"b":2} [1,2,3]
== empty
map       []
filter    []
take      [] [] []
skip      [] [] []
chunk     [] []
concat    []
zip       [] []
reduce    null 10
any/all   [false,true,false,true]
first     [null,null]
count     0
collect   [] [] []
== no arguments
string(2) "[]"
string(2) "[]"
