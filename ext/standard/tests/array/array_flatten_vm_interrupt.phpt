--TEST--
array_flatten() does not stop for a VM interrupt that is not a timeout
--EXTENSIONS--
zend_test
--INI--
zend_test.rearm_vm_interrupt=1
--FILE--
<?php
/* With this INI setting, EG(vm_interrupt) is always set. Only a timeout must
 * stop the function. */
var_dump(array_flatten([1, [2, [3, [4]]], 5]));
var_dump(array_flatten([[1], [[2]]], 1));
var_dump(array_flatten(['a' => 1, 'b' => 2]));
?>
--EXPECT--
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
array(2) {
  [0]=>
  int(1)
  [1]=>
  array(1) {
    [0]=>
    int(2)
  }
}
array(2) {
  [0]=>
  int(1)
  [1]=>
  int(2)
}
