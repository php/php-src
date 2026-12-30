--TEST--
Locale likely-subtag functions reset the intl error on success
--EXTENSIONS--
intl
--FILE--
<?php
$formatter = new IntlDateFormatter(
    'en_US',
    IntlDateFormatter::NONE,
    IntlDateFormatter::NONE,
    'UTC',
    IntlDateFormatter::GREGORIAN,
    'yyyy'
);

$formatter->parse('x');
var_dump(Locale::addLikelySubtags('en'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());

$formatter->parse('x');
var_dump(locale_minimize_subtags('en_Latn_US'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());
?>
--EXPECT--
string(10) "en_Latn_US"
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
string(2) "en"
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
