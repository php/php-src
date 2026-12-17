--TEST--
GH-25971: include expressions are not formatted as function calls in stack traces
--FILE--
<?php
ini_set('zend.exception_string_param_max_len', '1024');

if (!isset($test123)) {
    $test123 = 1;
    include __FILE__;
} else {
    function moh()
    {
        hey();
    }
    moh();
}
?>
--EXPECTF--
Fatal error: Uncaught Error: Call to undefined function hey() in %s:%d
Stack trace:
#0 %s(%d): moh()
#1 %s(%d): include '%s'
#2 {main}
  thrown in %s on line %d
