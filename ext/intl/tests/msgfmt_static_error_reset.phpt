--TEST--
MessageFormatter::formatMessage() and parseMessage() reset the intl error on success
--EXTENSIONS--
intl
--FILE--
<?php
$df = new IntlDateFormatter('en_US', IntlDateFormatter::NONE, IntlDateFormatter::NONE, 'UTC', IntlDateFormatter::GREGORIAN, 'yyyy');

var_dump($df->parse('x'));
var_dump(intl_get_error_message());
var_dump(MessageFormatter::formatMessage('en_US', '{0}', [1]));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());

var_dump($df->parse('x'));
var_dump(MessageFormatter::parseMessage('en_US', '{0}', '1'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());

var_dump($df->parse('x'));
var_dump(msgfmt_format_message('en_US', '{0}', [1]));
var_dump(intl_get_error_message());

var_dump($df->parse('x'));
var_dump(msgfmt_parse_message('en_US', '{0}', '1'));
var_dump(intl_get_error_message());
?>
--EXPECTF--
bool(false)
string(%d) "%SDate parsing failed: U_PARSE_ERROR"
string(1) "1"
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
bool(false)
array(1) {
  [0]=>
  string(1) "1"
}
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
bool(false)
string(1) "1"
string(12) "U_ZERO_ERROR"
bool(false)
array(1) {
  [0]=>
  string(1) "1"
}
string(12) "U_ZERO_ERROR"
