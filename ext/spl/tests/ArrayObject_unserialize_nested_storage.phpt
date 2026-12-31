--TEST--
ArrayObject: unserializing into an object that wraps another ArrayObject
--FILE--
<?php
$ao = new ArrayObject(new ArrayObject([1, 2]));
$ao->unserialize('x:i:0;a:1:{i:0;i:5;};m:a:0:{}');
var_dump(count($ao), $ao->getArrayCopy());

$ao = new ArrayObject(new ArrayObject([1, 2]));
$ao->unserialize('x:i:16777216;m:a:0:{}');
var_dump(count($ao));
sort_and_dump($ao);

$ao = new ArrayObject(new ArrayObject([1, 2]));
$ao->__unserialize([16777216, null, [], null]);
sort_and_dump($ao);

function sort_and_dump(ArrayObject $ao) {
    $ao['b'] = 2;
    $ao['a'] = 1;
    $ao->ksort();
    var_dump($ao->getArrayCopy());
}
?>
--EXPECTF--
Deprecated: ArrayObject::__construct(): Using an object as a backing array for ArrayObject is deprecated, as it allows violating class constraints and invariants in %s on line %d
int(1)
array(1) {
  [0]=>
  int(5)
}

Deprecated: ArrayObject::__construct(): Using an object as a backing array for ArrayObject is deprecated, as it allows violating class constraints and invariants in %s on line %d
int(0)
array(2) {
  ["a"]=>
  int(1)
  ["b"]=>
  int(2)
}

Deprecated: ArrayObject::__construct(): Using an object as a backing array for ArrayObject is deprecated, as it allows violating class constraints and invariants in %s on line %d
array(2) {
  ["a"]=>
  int(1)
  ["b"]=>
  int(2)
}
