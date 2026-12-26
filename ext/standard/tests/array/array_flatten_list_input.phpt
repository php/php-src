--TEST--
array_flatten() with an input that has no nested array to flatten
--FILE--
<?php
echo "A list is returned without a change:\n";
$list = [1, 2, 3];
$result = array_flatten($list);
var_dump($result === $list);

echo "A change to the result does not change the input:\n";
$result[] = 4;
var_dump($list);

echo "Depth 0 with a list of arrays:\n";
$nested = [[1], [2]];
$result = array_flatten($nested, 0);
var_dump($result === $nested);
$result[0][] = 'x';
var_dump($nested[0]);

echo "The next index comes after the last value:\n";
$tail = [1, 2, 3];
unset($tail[2]);
$result = array_flatten($tail);
$result[] = 'x';
var_dump($result);
$result = array_flatten($tail, 0);
$result[] = 'y';
var_dump(array_key_last($result));
?>
--EXPECT--
A list is returned without a change:
bool(true)
A change to the result does not change the input:
array(3) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
}
Depth 0 with a list of arrays:
bool(true)
array(1) {
  [0]=>
  int(1)
}
The next index comes after the last value:
array(3) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  string(1) "x"
}
int(2)
