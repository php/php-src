--TEST--
Observers see a native generator like a userland generator
--EXTENSIONS--
zend_test
--INI--
zend_test.observer.enabled=1
zend_test.observer.observe_all=1
zend_test.observer.show_output=1
zend_test.observer.show_return_value=1
--FILE--
<?php
foreach (zend_test_native_generator_range(2, "ret") as $v) {
    echo $v, "\n";
}
?>
--EXPECTF--
<!-- init '%s' -->
<file '%s'>
  <!-- init zend_test_native_generator_range() -->
  <zend_test_native_generator_range>
  </zend_test_native_generator_range:0>
0
  <zend_test_native_generator_range>
  </zend_test_native_generator_range:1>
1
  <zend_test_native_generator_range>
  </zend_test_native_generator_range:'ret'>
</file '%s'>
