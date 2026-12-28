--TEST--
array_flatten() with the $depth argument
--FILE--
<?php
$array = ['a' => 1, 'b' => ['c' => 2, 'd' => ['e' => 3, 'f' => ['g' => 4]]]];

foreach ([0, 1, 2, 3, 4] as $depth) {
    echo "Depth $depth:\n";
    var_dump(array_flatten($array, $depth));
}

echo "Depth PHP_INT_MAX is the default:\n";
var_dump(array_flatten($array, PHP_INT_MAX) === array_flatten($array));

echo "Depth 0 gives the same result as array_values():\n";
var_dump(array_flatten($array, 0) === array_values($array));
var_dump(array_flatten([3 => 'x', 1 => [2]], 0) === array_values([3 => 'x', 1 => [2]]));

echo "Named argument:\n";
var_dump(array_flatten(depth: 1, array: [[1], [[2]]]));
?>
--EXPECT--
Depth 0:
array(2) {
  [0]=>
  int(1)
  [1]=>
  array(2) {
    ["c"]=>
    int(2)
    ["d"]=>
    array(2) {
      ["e"]=>
      int(3)
      ["f"]=>
      array(1) {
        ["g"]=>
        int(4)
      }
    }
  }
}
Depth 1:
array(3) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  array(2) {
    ["e"]=>
    int(3)
    ["f"]=>
    array(1) {
      ["g"]=>
      int(4)
    }
  }
}
Depth 2:
array(4) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
  [3]=>
  array(1) {
    ["g"]=>
    int(4)
  }
}
Depth 3:
array(4) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
  [3]=>
  int(4)
}
Depth 4:
array(4) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
  [3]=>
  int(4)
}
Depth PHP_INT_MAX is the default:
bool(true)
Depth 0 gives the same result as array_values():
bool(true)
bool(true)
Named argument:
array(2) {
  [0]=>
  int(1)
  [1]=>
  array(1) {
    [0]=>
    int(2)
  }
}
