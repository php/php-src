--TEST--
LazyIterator: the Closure used to call iterator_map() or iterator_filter() is freed before iteration
--FILE--
<?php

foreach (['iterator_map', 'iterator_filter'] as $name) {
    $create = Closure::fromCallable($name);
    $iterator = $create([1, 2, 3], fn ($x) => $x * 2);
    unset($create);
    var_dump(iterator_to_array($iterator));

    $create = Closure::fromCallable($name);
    $iterator = $create([1, 2, 3], fn ($x) => $x * 2);
    unset($create);
    foreach ($iterator as $key => $value) {
        echo $key, ' => ', $value, "\n";
    }
}

?>
--EXPECT--
array(3) {
  [0]=>
  int(2)
  [1]=>
  int(4)
  [2]=>
  int(6)
}
0 => 2
1 => 4
2 => 6
array(3) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
}
0 => 1
1 => 2
2 => 3
