--TEST--
Internal optional parameters report E_DEPRECATED only for supplied arguments
--EXTENSIONS--
zend_test
--FILE--
<?php
set_error_handler(static function ($level, $message) {
    if ($level !== E_DEPRECATED) throw new Exception($message);
    echo "$message\n";
});
var_dump(zend_test_deprecated_parameter(value: 42));
zend_test_deprecated_parameter(null);
$bound = zend_test_deprecated_parameter(null, ?);
echo "bound\n";
var_dump($bound(7), $bound(8));
$open = zend_test_deprecated_parameter(value: 9, ...);
$open();
$open(null);
?>
--EXPECT--
int(42)
zend_test_deprecated_parameter(): Passing argument #1 ($legacy) is deprecated since 1.0, omit $legacy
zend_test_deprecated_parameter(): Passing argument #1 ($legacy) is deprecated since 1.0, omit $legacy
bound
int(7)
int(8)
zend_test_deprecated_parameter(): Passing argument #1 ($legacy) is deprecated since 1.0, omit $legacy
