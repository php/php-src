--TEST--
gen_stub.php: attributes on a namespaced function and its parameters
--EXTENSIONS--
zend_test
--FILE--
<?php

\ZendTestNS2\namespaced_nodiscard_func("foo");

$function = new ReflectionFunction('ZendTestNS2\namespaced_nodiscard_func');
var_dump($function->getAttributes()[0]->newInstance());
var_dump($function->getParameters()[0]->getAttributes()[0]->newInstance());

?>
--EXPECTF--
Warning: The return value of function ZendTestNS2\namespaced_nodiscard_func() should either be used or intentionally ignored by casting it as (void), custom message in %s on line %d
object(NoDiscard)#%d (1) {
  ["message"]=>
  string(14) "custom message"
}
object(ZendTestParameterAttribute)#%d (1) {
  ["parameter"]=>
  string(5) "value"
}
