--TEST--
Cloning a MultipleIterator preserves its flags
--FILE--
<?php
$m = new MultipleIterator(MultipleIterator::MIT_NEED_ALL | MultipleIterator::MIT_KEYS_ASSOC);
$m->attachIterator(new ArrayIterator([1, 2]), 'a');
$m->attachIterator(new ArrayIterator(['x']), 'b');

$c = clone $m;
var_dump($c->getFlags() === $m->getFlags());
foreach ($c as $key => $value) {
    var_dump($key, $value);
}
?>
--EXPECT--
bool(true)
array(2) {
  ["a"]=>
  int(0)
  ["b"]=>
  int(0)
}
array(2) {
  ["a"]=>
  int(1)
  ["b"]=>
  string(1) "x"
}
