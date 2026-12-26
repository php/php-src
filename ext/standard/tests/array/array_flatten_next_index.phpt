--TEST--
array_flatten() gives a list that accepts a new element at the next index
--FILE--
<?php
echo "Input with keys and without a nested array:\n";
$result = array_flatten(['a' => 1, 5 => 2, 'b' => 3]);
$result[] = 'new';
var_dump($result === [1, 2, 3, 'new']);

echo "Depth 0 with nested arrays:\n";
$nested = ['a' => [1], 'b' => [[2]]];
$result = array_flatten($nested, 0);
var_dump($result === array_values($nested));
$result[] = 'new';
var_dump(array_key_last($result));

echo "Nested arrays with keys that are not in sequence:\n";
$result = array_flatten([5 => [1], 9 => [2, [3]]]);
$result[] = 'new';
var_dump(array_key_last($result));

echo "Only empty arrays:\n";
$result = array_flatten([[], [[]]]);
$result[] = 'new';
var_dump($result);
?>
--EXPECT--
Input with keys and without a nested array:
bool(true)
Depth 0 with nested arrays:
bool(true)
int(2)
Nested arrays with keys that are not in sequence:
int(3)
Only empty arrays:
array(1) {
  [0]=>
  string(3) "new"
}
