--TEST--
IntlCalendar::getTemporalMonthCode() distinguishes regular and leap months
--EXTENSIONS--
intl
--SKIPIF--
<?php
if (!function_exists('intlcal_get_temporal_month_code')) die('skip ICU Temporal month codes unavailable');
?>
--FILE--
<?php
$gregorian = IntlCalendar::createInstance('UTC', 'en@calendar=gregorian');
$gregorian->setDate(2024, 1, 29);
var_dump($gregorian->getTemporalMonthCode());

$hebrew = IntlCalendar::createInstance('UTC', 'en@calendar=hebrew');
$hebrew->setDate(5784, 5, 1); // Adar I
var_dump(intlcal_get_temporal_month_code($hebrew));
$hebrew->setDate(5784, 6, 1); // Adar II
var_dump($hebrew->getTemporalMonthCode());

$gregorian->setLenient(false);
$gregorian->setDate(2023, 1, 29);
var_dump($gregorian->getTemporalMonthCode());
var_dump($gregorian->getErrorCode() === U_ILLEGAL_ARGUMENT_ERROR);
?>
--EXPECT--
string(3) "M02"
string(4) "M05L"
string(3) "M06"
bool(false)
bool(true)
