--TEST--
Locale::isRightToLeft() resets the intl error on success
--EXTENSIONS--
intl
--FILE--
<?php
$df = new IntlDateFormatter('en_US', IntlDateFormatter::NONE, IntlDateFormatter::NONE, 'UTC', IntlDateFormatter::GREGORIAN, 'yyyy');

var_dump($df->parse('x'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(Locale::isRightToLeft('ar'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());

var_dump($df->parse('x'));
var_dump(locale_is_right_to_left('en'));
var_dump(intl_error_name(intl_get_error_code()));
?>
--EXPECT--
bool(false)
string(13) "U_PARSE_ERROR"
bool(true)
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
bool(false)
bool(false)
string(12) "U_ZERO_ERROR"
