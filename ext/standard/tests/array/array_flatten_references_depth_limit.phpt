--TEST--
array_flatten() with references at the depth limit and below it
--FILE--
<?php
echo "A reference with a refcount of 1 at the depth limit is copied as a value:\n";
$inner = [[3]];
$reference = &$inner[0];
unset($reference);
$result = array_flatten([$inner], 1);
$result[0][] = 4;
var_dump($inner[0]);

echo "A reference with a refcount of 1 to a nested array is flattened:\n";
$outer = [[1, 2], 3];
$reference = &$outer[0];
unset($reference);
var_dump(array_flatten($outer));

echo "The same reference two times:\n";
$value = 'a';
$result = array_flatten([[&$value], [[&$value]]]);
$result[0] = 'b';
var_dump($result[1], $value);

echo "A typed property reference stays a reference:\n";
class Holder { public int $number = 1; }
$holder = new Holder();
$result = array_flatten([[&$holder->number]]);
$result[0] = 5;
var_dump($holder->number);
try {
    $result[0] = 'not a number';
} catch (Throwable $e) {
    echo $e::class, "\n";
}
?>
--EXPECT--
A reference with a refcount of 1 at the depth limit is copied as a value:
array(1) {
  [0]=>
  int(3)
}
A reference with a refcount of 1 to a nested array is flattened:
array(3) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
}
The same reference two times:
string(1) "b"
string(1) "b"
A typed property reference stays a reference:
int(5)
TypeError
