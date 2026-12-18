--TEST--
array_transpose(): memory stays proportional to the number of values for sparse input
--INI--
memory_limit=32M
--FILE--
<?php

// One wide row followed by many empty rows. Columns must not be pre-sized
// for every row, or this needs hundreds of megabytes (GH-26236 review).
$rows = [range(1, 1000), ...array_fill(0, 10000, [])];
$result = array_transpose($rows);
var_dump(count($result), count($result[0]), $result[999]);

// The same with string row keys.
$keyed = ['first' => range(1, 1000)];
for ($i = 0; $i < 10000; $i++) {
    $keyed["row$i"] = [];
}
$result = array_transpose($keyed);
var_dump(count($result), $result[999]);

?>
--EXPECT--
int(1000)
int(1)
array(1) {
  [0]=>
  int(1000)
}
int(1000)
array(1) {
  ["first"]=>
  int(1000)
}
