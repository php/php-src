--TEST--
GH-26098 (ReflectionAttribute::getName() UAF when a closure's op_array is destroyed)
--FILE--
<?php
#[Attribute(Attribute::TARGET_ALL)]
class A { public function __construct(public $x = 1) {} }

$fn = eval('return #[A(42)] function (#[A(43)] $p) {};');
$funcAttr = (new ReflectionFunction($fn))->getAttributes()[0];
$paramAttr = (new ReflectionParameter($fn, 0))->getAttributes()[0];
unset($fn);

foreach ([$funcAttr, $paramAttr] as $attr) {
    var_dump($attr->getName());
    var_dump($attr->getArguments());
    var_dump($attr->newInstance());
    echo $attr;
}
?>
--EXPECTF--
string(1) "A"
array(1) {
  [0]=>
  int(42)
}
object(A)#%d (1) {
  ["x"]=>
  int(42)
}
Attribute [ A ] {
  - Arguments [1] {
    Argument #0 [ 42 ]
  }
}
string(1) "A"
array(1) {
  [0]=>
  int(43)
}
object(A)#%d (1) {
  ["x"]=>
  int(43)
}
Attribute [ A ] {
  - Arguments [1] {
    Argument #0 [ 43 ]
  }
}
