--TEST--
array_flatten() basic behavior
--FILE--
<?php
echo "Nested arrays:\n";
var_dump(array_flatten([1, [2, [3, [4]]]]));

echo "\nKeys are discarded:\n";
var_dump(array_flatten(['a' => 1, 'b' => ['c' => 2, 'a' => 3], 5 => [10 => 4, 20 => 5]]));

echo "\nHoles are discarded:\n";
$holes = ['a', 'b', 'c'];
unset($holes[1]);
var_dump(array_flatten([$holes, $holes]));
var_dump(array_flatten($holes));

echo "\nEmpty arrays:\n";
var_dump(array_flatten([]));
var_dump(array_flatten([[], [[]], [[], [[]]]]));
var_dump(array_flatten([1, [], [[]], 2]));

echo "\nValue types:\n";
var_dump(array_flatten([null, [true, false], [[1.5, 'str']], [[[42]]]]));

echo "\nObjects are not flattened:\n";
$object = new stdClass();
$arrayObject = new ArrayObject([1, 2]);
$generator = (function () { yield 1; })();
$result = array_flatten([$object, [$arrayObject, [$generator]]]);
var_dump(count($result));
var_dump($result[0] === $object, $result[1] === $arrayObject, $result[2] === $generator);

echo "\nThe same array two times:\n";
$shared = [1, 2];
var_dump(array_flatten([$shared, [$shared]]));

echo "\nThe result is a list:\n";
var_dump(array_is_list(array_flatten(['x' => ['y' => 1, 'z' => [2]]])));

echo "\nThe input does not change:\n";
$input = ['a' => [1, [2]]];
$result = array_flatten($input);
$result[] = 3;
var_dump($input);
?>
--EXPECT--
Nested arrays:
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

Keys are discarded:
array(5) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
  [3]=>
  int(4)
  [4]=>
  int(5)
}

Holes are discarded:
array(4) {
  [0]=>
  string(1) "a"
  [1]=>
  string(1) "c"
  [2]=>
  string(1) "a"
  [3]=>
  string(1) "c"
}
array(2) {
  [0]=>
  string(1) "a"
  [1]=>
  string(1) "c"
}

Empty arrays:
array(0) {
}
array(0) {
}
array(2) {
  [0]=>
  int(1)
  [1]=>
  int(2)
}

Value types:
array(6) {
  [0]=>
  NULL
  [1]=>
  bool(true)
  [2]=>
  bool(false)
  [3]=>
  float(1.5)
  [4]=>
  string(3) "str"
  [5]=>
  int(42)
}

Objects are not flattened:
int(3)
bool(true)
bool(true)
bool(true)

The same array two times:
array(4) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(1)
  [3]=>
  int(2)
}

The result is a list:
bool(true)

The input does not change:
array(1) {
  ["a"]=>
  array(2) {
    [0]=>
    int(1)
    [1]=>
    array(1) {
      [0]=>
      int(2)
    }
  }
}
