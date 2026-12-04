--TEST--
GH-26058 (Creating a reference to a filter_var_array option breaks the filtering)
--EXTENSIONS--
filter
--FILE--
<?php

$data = [
    'key1' => "asdf",
    'key2' => "42",
    'key3' => "x",
];
$options = [
    'key1' => ['filter' => FILTER_VALIDATE_INT],
    'key2' => ['filter' => FILTER_VALIDATE_INT],
    'key3' => FILTER_VALIDATE_INT,
];

array_walk($options, fn(&$x) => $x);
var_dump(filter_var_array($data, $options));

?>
--EXPECT--
array(3) {
  ["key1"]=>
  bool(false)
  ["key2"]=>
  int(42)
  ["key3"]=>
  bool(false)
}
