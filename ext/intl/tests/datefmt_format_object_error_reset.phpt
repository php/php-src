--TEST--
IntlDateFormatter::formatObject() resets the intl error on success
--EXTENSIONS--
intl
--FILE--
<?php
$df = new IntlDateFormatter('en_US', IntlDateFormatter::NONE, IntlDateFormatter::NONE, 'UTC', IntlDateFormatter::GREGORIAN, 'yyyy');
$date = new DateTime('@0');

var_dump($df->parse('x'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(IntlDateFormatter::formatObject($date, 'yyyy', 'en_US'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());

var_dump($df->parse('x'));
var_dump(datefmt_format_object($date, 'yyyy', 'en_US'));
var_dump(intl_error_name(intl_get_error_code()));
?>
--EXPECT--
bool(false)
string(13) "U_PARSE_ERROR"
string(4) "1970"
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
bool(false)
string(4) "1970"
string(12) "U_ZERO_ERROR"
