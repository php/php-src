--TEST--
IntlDateFormatter::formatObject(): invalid locale is rejected
--EXTENSIONS--
intl
--INI--
date.timezone=UTC
--FILE--
<?php
$dt = new DateTime('2026-01-02 03:04:05');
$cal = IntlCalendar::fromDateTime($dt, 'en_US');

var_dump(IntlDateFormatter::formatObject($dt, IntlDateFormatter::LONG, 'aaaaaaaaaaaa'));
echo intl_get_error_message(), "\n";
var_dump(IntlDateFormatter::formatObject($dt, [IntlDateFormatter::SHORT, IntlDateFormatter::NONE], 'aaaaaaaaaaaa'));
var_dump(IntlDateFormatter::formatObject($dt, null, 'aaaaaaaaaaaa'));
var_dump(IntlDateFormatter::formatObject($dt, 'yyyy', 'aaaaaaaaaaaa'));
var_dump(IntlDateFormatter::formatObject($cal, IntlDateFormatter::LONG, 'aaaaaaaaaaaa'));

// An invalid format is still reported before the locale
var_dump(IntlDateFormatter::formatObject($dt, 12345, 'aaaaaaaaaaaa'));
echo intl_get_error_message(), "\n";

ini_set('intl.default_locale', 'aaaaaaaaaaaa');
var_dump(IntlDateFormatter::formatObject($dt));
echo intl_get_error_message(), "\n";

var_dump(IntlDateFormatter::formatObject($dt, 'yyyy', 'en_US'));
echo intl_get_error_message(), "\n";
?>
--EXPECT--
bool(false)
IntlDateFormatter::formatObject(): invalid locale: U_ILLEGAL_ARGUMENT_ERROR
bool(false)
bool(false)
bool(false)
bool(false)
bool(false)
IntlDateFormatter::formatObject(): the date/time format type is invalid: U_ILLEGAL_ARGUMENT_ERROR
bool(false)
IntlDateFormatter::formatObject(): invalid locale: U_ILLEGAL_ARGUMENT_ERROR
string(4) "2026"
U_ZERO_ERROR
