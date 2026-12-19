--TEST--
iterator_* functions that consume a LazyIterator
--FILE--
<?php

function gen() {
    yield 'a' => 1;
    yield 'b' => 2;
    yield 'a' => 3;
    yield 'c' => 4;
}

echo "-- to_array\n";
var_dump(iterator_to_array(iterator_map(gen(), fn ($x) => $x * 10)));
var_dump(iterator_to_array(iterator_map(gen(), fn ($x) => $x * 10), false));
var_dump(iterator_to_array(iterator_keys(['x' => 1, 5 => 2])));
var_dump(iterator_to_array(iterator_slice([1, 2, 3, 4], 1, 2)));
var_dump(iterator_to_array(iterator_filter([])));

echo "-- keys that are not array keys\n";
$keys = (function () {
    yield 1.5 => 'float';
    yield null => 'null';
    yield true => 'bool';
})();
var_dump(iterator_to_array(iterator_values(iterator_map($keys, fn ($x) => $x))));
$keys = (function () {
    yield true => 'bool';
    yield [] => 'array';
    yield 'never' => 'never';
})();
try {
    var_dump(iterator_to_array(iterator_filter($keys, fn ($x) => true)));
} catch (Throwable $e) {
    echo get_class($e), ': ', $e->getMessage(), "\n";
}

echo "-- the iterator stays where the function stopped\n";
$it = iterator_map(gen(), fn ($x) => $x * 10);
var_dump(iterator_find($it, fn ($x) => $x === 20));
var_dump($it->key(), $it->current(), $it->valid());
$it->next();
var_dump($it->key(), $it->current());
try {
    iterator_to_array($it);
} catch (Throwable $e) {
    echo get_class($e), ': ', $e->getMessage(), "\n";
}

echo "-- consumed iterator\n";
$it = iterator_filter([1, 2, 3], fn ($x) => $x > 1);
var_dump(iterator_reduce($it, fn ($carry, $x) => $carry + $x, 0));
var_dump($it->valid(), $it->current());
try {
    iterator_to_array($it);
} catch (Throwable $e) {
    echo get_class($e), ': ', $e->getMessage(), "\n";
}
try {
    iterator_any($it, fn () => true);
} catch (Throwable $e) {
    echo get_class($e), ': ', $e->getMessage(), "\n";
}

echo "-- exception in a callback\n";
$it = iterator_map([1, 2, 3], function ($x) {
    if ($x === 2) {
        throw new Exception('map');
    }
    return $x;
});
try {
    iterator_to_array($it);
} catch (Throwable $e) {
    echo get_class($e), ': ', $e->getMessage(), "\n";
}
var_dump($it->valid());
$it = iterator_values([1, 2, 3]);
try {
    iterator_all($it, function ($x) {
        if ($x === 2) {
            throw new Exception('all');
        }
        return true;
    });
} catch (Throwable $e) {
    echo get_class($e), ': ', $e->getMessage(), "\n";
}
var_dump($it->valid(), $it->current());

echo "-- callback that uses the iterator\n";
$it = iterator_values([1, 2, 3, 4, 5]);
var_dump(iterator_reduce($it, function ($carry, $x) use ($it) {
    $it->next();
    return $carry + $x;
}, 0));
$it = iterator_values([1, 2, 3]);
var_dump(iterator_find($it, function ($x) use (&$it) {
    $it = null;
    return $x === 3;
}));
$it = iterator_map([1, 2, 3], function ($x) use (&$it) {
    try {
        iterator_to_array($it);
    } catch (Throwable $e) {
        echo get_class($e), ': ', $e->getMessage(), "\n";
    }
    return $x;
});
var_dump(iterator_to_array($it));

echo "-- values with destructors\n";
class D {
    public function __construct(public int $id) {}
    public function __destruct() { echo "destruct {$this->id}\n"; }
}
$it = iterator_map([1, 2], fn ($x) => new D($x));
var_dump(iterator_any($it, function (D $d) { echo "check {$d->id}\n"; return false; }));
echo "done\n";
?>
--EXPECT--
-- to_array
array(3) {
  ["a"]=>
  int(30)
  ["b"]=>
  int(20)
  ["c"]=>
  int(40)
}
array(4) {
  [0]=>
  int(10)
  [1]=>
  int(20)
  [2]=>
  int(30)
  [3]=>
  int(40)
}
array(2) {
  [0]=>
  string(1) "x"
  [1]=>
  int(5)
}
array(2) {
  [1]=>
  int(2)
  [2]=>
  int(3)
}
array(0) {
}
-- keys that are not array keys
array(3) {
  [0]=>
  string(5) "float"
  [1]=>
  string(4) "null"
  [2]=>
  string(4) "bool"
}
TypeError: Cannot access offset of type array on array
-- the iterator stays where the function stopped
int(20)
string(1) "b"
int(20)
bool(true)
string(1) "a"
int(30)
Exception: Cannot rewind a LazyIterator that was already run
-- consumed iterator
int(5)
bool(false)
NULL
Exception: Cannot rewind a LazyIterator that was already run
Exception: Cannot rewind a LazyIterator that was already run
-- exception in a callback
Exception: map
bool(false)
Exception: all
bool(true)
int(2)
-- callback that uses the iterator
int(9)
int(3)
Exception: Cannot rewind a LazyIterator that was already run
Exception: Cannot rewind a LazyIterator that was already run
array(3) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
}
-- values with destructors
check 1
destruct 1
check 2
destruct 2
bool(false)
done
