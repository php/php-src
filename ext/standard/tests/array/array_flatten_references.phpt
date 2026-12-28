--TEST--
array_flatten() with references
--FILE--
<?php
echo "A reference to a value stays a reference:\n";
$value = 1;
$result = array_flatten([[&$value]]);
$result[0] = 2;
var_dump($value);

echo "A reference with a refcount of 1 is copied as a value:\n";
$inner = [1];
$reference = &$inner[0];
unset($reference);
$result = array_flatten([$inner]);
$result[0] = 2;
var_dump($inner[0]);

echo "A reference to a nested array is flattened:\n";
$nested = [1, [2]];
var_dump(array_flatten([&$nested, 3]));

echo "A reference at the depth limit stays a reference:\n";
$limit = [3];
$result = array_flatten([[&$limit]], 1);
$result[0][] = 4;
var_dump($limit);
?>
--EXPECT--
A reference to a value stays a reference:
int(2)
A reference with a refcount of 1 is copied as a value:
int(1)
A reference to a nested array is flattened:
array(3) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
}
A reference at the depth limit stays a reference:
array(2) {
  [0]=>
  int(3)
  [1]=>
  int(4)
}
