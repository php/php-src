--TEST--
IntlDateFormatter::formatObject() sets an error code when the object is not supported
--EXTENSIONS--
intl
--FILE--
<?php
var_dump(IntlDateFormatter::formatObject(new stdClass));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_is_failure(intl_get_error_code()));

var_dump(datefmt_format_object(new stdClass));
var_dump(intl_error_name(intl_get_error_code()));
?>
--EXPECT--
bool(false)
string(24) "U_ILLEGAL_ARGUMENT_ERROR"
bool(true)
bool(false)
string(24) "U_ILLEGAL_ARGUMENT_ERROR"
