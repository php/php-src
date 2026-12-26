--TEST--
MessageFormatter::formatMessage() stores the error code when the pattern is rejected
--EXTENSIONS--
intl
--FILE--
<?php
// A failure in another class leaves U_PARSE_ERROR behind.
$df = new IntlDateFormatter('en_US', IntlDateFormatter::NONE, IntlDateFormatter::NONE, 'UTC', IntlDateFormatter::GREGORIAN, 'yyyy');
var_dump($df->parse('x'));
var_dump(intl_error_name(intl_get_error_code()));

var_dump(MessageFormatter::formatMessage('en_US', '{0,', [1]));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());

var_dump($df->parse('x'));
var_dump(msgfmt_format_message('en_US', '{0,', [1]));
var_dump(intl_error_name(intl_get_error_code()));
?>
--EXPECTF--
bool(false)
string(13) "U_PARSE_ERROR"
bool(false)
string(18) "U_UNMATCHED_BRACES"
string(%d) "%SCreating message formatter failed: U_UNMATCHED_BRACES"
bool(false)
bool(false)
string(18) "U_UNMATCHED_BRACES"
