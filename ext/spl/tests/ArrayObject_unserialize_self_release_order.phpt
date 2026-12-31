--TEST--
ArrayObject: destructors of old elements replace the storage while unserializing an object that is its own storage
--FILE--
<?php
class D {
    public function __destruct() {
        global $ao;
        $ao->exchangeArray([7]);
    }
}

$ao = new ArrayObject(['pad' => str_repeat('A', 64), 'd' => new D]);
$ao->unserialize('x:i:16777216;m:a:0:{}');
var_dump($ao->getArrayCopy());

$ao = new ArrayObject(['pad' => str_repeat('A', 64), 'd' => new D]);
$ao->__unserialize([16777216, null, [], null]);
var_dump($ao->getArrayCopy());
?>
--EXPECT--
array(1) {
  [0]=>
  int(7)
}
array(1) {
  [0]=>
  int(7)
}
