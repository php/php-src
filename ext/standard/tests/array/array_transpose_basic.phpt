--TEST--
array_transpose(): basic behaviour
--FILE--
<?php

echo "List of lists:\n";
var_dump(array_transpose([[1, 2, 3], ['a', 'b', 'c']]));

echo "Database-style rows become columns:\n";
var_dump(array_transpose([
    ['id' => 1, 'name' => 'Alice'],
    ['id' => 2, 'name' => 'Bob'],
]));

echo "Keys of both levels are kept:\n";
var_dump(array_transpose([
    'r1' => ['x' => 1, 'y' => 2],
    'r2' => ['x' => 3, 'y' => 4],
]));

echo "A single row:\n";
var_dump(array_transpose([['a', 'b']]));

?>
--EXPECT--
List of lists:
array(3) {
  [0]=>
  array(2) {
    [0]=>
    int(1)
    [1]=>
    string(1) "a"
  }
  [1]=>
  array(2) {
    [0]=>
    int(2)
    [1]=>
    string(1) "b"
  }
  [2]=>
  array(2) {
    [0]=>
    int(3)
    [1]=>
    string(1) "c"
  }
}
Database-style rows become columns:
array(2) {
  ["id"]=>
  array(2) {
    [0]=>
    int(1)
    [1]=>
    int(2)
  }
  ["name"]=>
  array(2) {
    [0]=>
    string(5) "Alice"
    [1]=>
    string(3) "Bob"
  }
}
Keys of both levels are kept:
array(2) {
  ["x"]=>
  array(2) {
    ["r1"]=>
    int(1)
    ["r2"]=>
    int(3)
  }
  ["y"]=>
  array(2) {
    ["r1"]=>
    int(2)
    ["r2"]=>
    int(4)
  }
}
A single row:
array(2) {
  [0]=>
  array(1) {
    [0]=>
    string(1) "a"
  }
  [1]=>
  array(1) {
    [0]=>
    string(1) "b"
  }
}
