--TEST--
numfmt_set_pattern() with invalid pattern
--EXTENSIONS--
intl
--FILE--
<?php

$fmt = new NumberFormatter("en_US", NumberFormatter::PATTERN_DECIMAL);
$pattern = '0.0     .#.#.#';

var_dump($fmt->setPattern($pattern));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());
var_dump($fmt->getErrorMessage());
var_dump(numfmt_set_pattern($fmt, $pattern));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());
var_dump(numfmt_get_error_message($fmt));

?>
--EXPECT--
bool(false)
string(18) "U_UNQUOTED_SPECIAL"
string(98) "NumberFormatter::setPattern(): Error setting pattern value at line 0, offset 0: U_UNQUOTED_SPECIAL"
string(98) "NumberFormatter::setPattern(): Error setting pattern value at line 0, offset 0: U_UNQUOTED_SPECIAL"
bool(false)
string(18) "U_UNQUOTED_SPECIAL"
string(89) "numfmt_set_pattern(): Error setting pattern value at line 0, offset 0: U_UNQUOTED_SPECIAL"
string(89) "numfmt_set_pattern(): Error setting pattern value at line 0, offset 0: U_UNQUOTED_SPECIAL"
