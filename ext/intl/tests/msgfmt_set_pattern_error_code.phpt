--TEST--
MessageFormatter::setPattern() stores the error code globally when the pattern is rejected
--EXTENSIONS--
intl
--FILE--
<?php
$mf = new MessageFormatter('en_US', '{0}');
var_dump($mf->setPattern('{0,'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());
var_dump(intl_error_name($mf->getErrorCode()));
var_dump($mf->getErrorMessage());
var_dump($mf->getPattern());

var_dump(msgfmt_set_pattern($mf, '{0,'));
var_dump(intl_is_failure(intl_get_error_code()));
?>
--EXPECTF--
bool(false)
string(18) "U_UNMATCHED_BRACES"
string(%d) "%SError setting symbol value at line %i, offset %i: U_UNMATCHED_BRACES"
string(18) "U_UNMATCHED_BRACES"
string(%d) "%SError setting symbol value at line %i, offset %i: U_UNMATCHED_BRACES"
string(3) "{0}"
bool(false)
bool(true)
