--TEST--
GH-25919: Static variable with dynamic initializer in cloned or rebound closure
--FILE--
<?php

$c = function () {
    static $x = array_merge([0], [1]);
    static $n = intdiv(10, 2);
    $x[] = $n++;
    return [$x, $n];
};
var_dump($c());

$d = clone $c;
var_dump($d());

$e = $c->bindTo(null);
var_dump($e());

var_dump($c());

?>
--EXPECT--
array(2) {
  [0]=>
  array(3) {
    [0]=>
    int(0)
    [1]=>
    int(1)
    [2]=>
    int(5)
  }
  [1]=>
  int(6)
}
array(2) {
  [0]=>
  array(4) {
    [0]=>
    int(0)
    [1]=>
    int(1)
    [2]=>
    int(5)
    [3]=>
    int(6)
  }
  [1]=>
  int(7)
}
array(2) {
  [0]=>
  array(4) {
    [0]=>
    int(0)
    [1]=>
    int(1)
    [2]=>
    int(5)
    [3]=>
    int(6)
  }
  [1]=>
  int(7)
}
array(2) {
  [0]=>
  array(4) {
    [0]=>
    int(0)
    [1]=>
    int(1)
    [2]=>
    int(5)
    [3]=>
    int(6)
  }
  [1]=>
  int(7)
}
