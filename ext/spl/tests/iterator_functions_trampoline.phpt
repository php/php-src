--TEST--
iterator_* functions call a __call() or __callStatic() callback for every entry
--FILE--
<?php

class C {
    public function __call($name, $args) { echo "$name(", implode(', ', $args), ")\n"; return $args[0] > 1; }
    public static function __callStatic($name, $args) { echo "static $name(", implode(', ', $args), ")\n"; return $args[0] > 1; }
}

$c = new C;
$entries = ['a' => 1, 'b' => 2, 'c' => 3];

var_dump(iterator_to_array(iterator_map($entries, [$c, 'map'])));
var_dump(iterator_to_array(iterator_filter($entries, [C::class, 'filter'])));
var_dump(iterator_find($entries, [$c, 'find']));
var_dump(iterator_find_key($entries, [$c, 'findKey']));
var_dump(iterator_any($entries, [$c, 'any']));
var_dump(iterator_all(iterator_values($entries), [C::class, 'all']));

?>
--EXPECT--
map(1)
map(2)
map(3)
array(3) {
  ["a"]=>
  bool(false)
  ["b"]=>
  bool(true)
  ["c"]=>
  bool(true)
}
static filter(1)
static filter(2)
static filter(3)
array(2) {
  ["b"]=>
  int(2)
  ["c"]=>
  int(3)
}
find(1, a)
find(2, b)
int(2)
findKey(1, a)
findKey(2, b)
string(1) "b"
any(1, a)
any(2, b)
bool(true)
static all(1, 0)
bool(false)
