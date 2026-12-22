--TEST--
IntlTimeZone::getWindowsID() and getIDForWindowsID() reset the intl error on success
--EXTENSIONS--
intl
--SKIPIF--
<?php if (version_compare(INTL_ICU_VERSION, '52') < 0) die('skip for ICU >= 52'); ?>
--FILE--
<?php

var_dump(IntlTimeZone::getWindowsID('Invalid/Zone'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(IntlTimeZone::getWindowsID('America/Los_Angeles'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());

var_dump(IntlTimeZone::getIDForWindowsID('Invalid Zone'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(IntlTimeZone::getIDForWindowsID('Pacific Standard Time'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());

?>
--EXPECT--
bool(false)
string(24) "U_ILLEGAL_ARGUMENT_ERROR"
string(21) "Pacific Standard Time"
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
bool(false)
string(24) "U_ILLEGAL_ARGUMENT_ERROR"
string(19) "America/Los_Angeles"
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
