--TEST--
LazyIterator: a destructor of the current entry reads the iterator
--FILE--
<?php

class D {
    public function __destruct() {
        global $iterator, $seen;
        $seen[] = [$iterator->valid(), $iterator->current(), $iterator->key()];
    }
}

$seen = [];
$iterator = iterator_map([1, 2], fn ($x) => [new D, str_repeat('x', 100)]);
foreach ($iterator as $value) {
    unset($value);
}
var_dump($seen);

$seen = [];
function keys() {
    yield [new D, str_repeat('k', 100)] => 1;
    yield [new D, str_repeat('k', 100)] => 2;
}
$iterator = iterator_filter(keys());
foreach ($iterator as $key => $value) {
    unset($key);
}
var_dump($seen);

?>
--EXPECT--
array(2) {
  [0]=>
  array(3) {
    [0]=>
    bool(true)
    [1]=>
    NULL
    [2]=>
    NULL
  }
  [1]=>
  array(3) {
    [0]=>
    bool(true)
    [1]=>
    NULL
    [2]=>
    NULL
  }
}
array(2) {
  [0]=>
  array(3) {
    [0]=>
    bool(true)
    [1]=>
    NULL
    [2]=>
    NULL
  }
  [1]=>
  array(3) {
    [0]=>
    bool(false)
    [1]=>
    NULL
    [2]=>
    NULL
  }
}
