--TEST--
Locale::getDefault(), Locale::setDefault() and Locale::acceptFromHttp() reset the intl error
--EXTENSIONS--
intl
--FILE--
<?php
$default = Locale::getDefault();
$df = new IntlDateFormatter('en_US', IntlDateFormatter::NONE, IntlDateFormatter::NONE, 'UTC', IntlDateFormatter::GREGORIAN, 'yyyy');

var_dump($df->parse('x'));
var_dump(Locale::setDefault('en_US'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());

var_dump($df->parse('x'));
var_dump(Locale::getDefault());
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());

var_dump($df->parse('x'));
var_dump(locale_set_default('de_DE'));
var_dump(locale_get_default());
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());
Locale::setDefault($default);

var_dump($df->parse('x'));
var_dump(Locale::acceptFromHttp('en-US'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());
?>
--EXPECT--
bool(false)
bool(true)
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
bool(false)
string(5) "en_US"
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
bool(false)
bool(true)
string(5) "de_DE"
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
bool(false)
string(5) "en_US"
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
