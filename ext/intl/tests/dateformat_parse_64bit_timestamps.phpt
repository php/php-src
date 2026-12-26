--TEST--
IntlDateFormatter returns integer timestamps outside the 32-bit range on 64-bit builds
--EXTENSIONS--
intl
--SKIPIF--
<?php if (PHP_INT_SIZE !== 8) die('skip requires a 64-bit zend_long'); ?>
--FILE--
<?php
$fmt = new IntlDateFormatter('en_US', IntlDateFormatter::NONE, IntlDateFormatter::NONE,
    'UTC', IntlDateFormatter::GREGORIAN, 'yyyy-MM-dd HH:mm:ss.SSS');

foreach (['1901-12-13 20:45:51.000', '2038-01-19 03:14:08.000'] as $date) {
    var_dump($fmt->parse($date));
    var_dump($fmt->parseToCalendar($date));
}
?>
--EXPECT--
int(-2147483649)
int(-2147483649)
int(2147483648)
int(2147483648)
