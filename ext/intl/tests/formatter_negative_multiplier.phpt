--TEST--
NumberFormatter::getAttribute() distinguishes a multiplier of -1 from an unsupported attribute
--EXTENSIONS--
intl
--FILE--
<?php
$fmt = new NumberFormatter('en_US', NumberFormatter::DECIMAL);
var_dump($fmt->setAttribute(NumberFormatter::MULTIPLIER, -1));
var_dump($fmt->format(42));
var_dump($fmt->getAttribute(NumberFormatter::MULTIPLIER));
var_dump(intl_error_name($fmt->getErrorCode()));
var_dump(numfmt_get_attribute($fmt, NumberFormatter::MULTIPLIER));
var_dump(intl_error_name(intl_get_error_code()));

$fmt = new NumberFormatter('en_US', NumberFormatter::SPELLOUT);
var_dump($fmt->getAttribute(NumberFormatter::MULTIPLIER));
var_dump(intl_error_name($fmt->getErrorCode()));
?>
--EXPECT--
bool(true)
string(3) "-42"
int(-1)
string(12) "U_ZERO_ERROR"
int(-1)
string(12) "U_ZERO_ERROR"
bool(false)
string(19) "U_UNSUPPORTED_ERROR"
