--TEST--
array_transpose(): edge cases
--FILE--
<?php

echo "Empty input:\n";
var_dump(array_transpose([]));

echo "Only empty rows:\n";
var_dump(array_transpose([[], []]));

echo "Rows of different lengths: missing values are skipped, keys kept:\n";
var_dump(array_transpose([[1], [2, 3]]));

echo "Rows with different keys:\n";
var_dump(array_transpose([['a' => 1], ['b' => 2], ['a' => 3]]));

echo "Column order follows first appearance:\n";
var_dump(array_keys(array_transpose([['b' => 1, 'a' => 2], ['c' => 3, 'a' => 4]])));

echo "Transposing twice gives back a rectangular input:\n";
$m = ['r1' => ['x' => 1, 'y' => 2], 'r2' => ['x' => 3, 'y' => 4]];
var_dump(array_transpose(array_transpose($m)) === $m);

echo "Values that are arrays are not transposed further:\n";
var_dump(array_transpose([[[1, 2]], [[3, 4]]]));

echo "References are not carried into the result:\n";
$x = 1;
$rows = [[&$x]];
$t = array_transpose($rows);
$t[0][0] = 99;
var_dump($x);

echo "A row held by reference is accepted:\n";
$row = ['a' => 1];
var_dump(array_transpose([&$row]));

echo "Input is not modified:\n";
$in = [[1, 2], [3, 4]];
array_transpose($in);
var_dump($in === [[1, 2], [3, 4]]);

?>
--EXPECT--
Empty input:
array(0) {
}
Only empty rows:
array(0) {
}
Rows of different lengths: missing values are skipped, keys kept:
array(2) {
  [0]=>
  array(2) {
    [0]=>
    int(1)
    [1]=>
    int(2)
  }
  [1]=>
  array(1) {
    [1]=>
    int(3)
  }
}
Rows with different keys:
array(2) {
  ["a"]=>
  array(2) {
    [0]=>
    int(1)
    [2]=>
    int(3)
  }
  ["b"]=>
  array(1) {
    [1]=>
    int(2)
  }
}
Column order follows first appearance:
array(3) {
  [0]=>
  string(1) "b"
  [1]=>
  string(1) "a"
  [2]=>
  string(1) "c"
}
Transposing twice gives back a rectangular input:
bool(true)
Values that are arrays are not transposed further:
array(1) {
  [0]=>
  array(2) {
    [0]=>
    array(2) {
      [0]=>
      int(1)
      [1]=>
      int(2)
    }
    [1]=>
    array(2) {
      [0]=>
      int(3)
      [1]=>
      int(4)
    }
  }
}
References are not carried into the result:
int(1)
A row held by reference is accepted:
array(1) {
  ["a"]=>
  array(1) {
    [0]=>
    int(1)
  }
}
Input is not modified:
bool(true)
