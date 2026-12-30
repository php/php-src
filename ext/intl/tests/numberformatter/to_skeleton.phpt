--TEST--
IntlNumberFormatter::toSkeleton() exports a normalized, locale-independent skeleton
--EXTENSIONS--
intl
--SKIPIF--
<?php
if (!class_exists('IntlNumberFormatter')) {
    die('skip IntlNumberFormatter not available');
}
?>
--FILE--
<?php
$formatter = IntlNumberFormatter::createFromSkeleton('precision-integer currency/USD', 'en_US');
$other = IntlNumberFormatter::createFromSkeleton('currency/USD precision-integer', 'de_DE');

$skeleton = $formatter->toSkeleton();
var_dump($skeleton === $other->toSkeleton());

$restored = IntlNumberFormatter::createFromSkeleton($skeleton, 'en_US');
var_dump($restored->format(1234.75) === $formatter->format(1234.75));

$default = IntlNumberFormatter::createFromSkeleton('', 'en_US');
var_dump($default->format('invalid'));
var_dump($default->toSkeleton());
var_dump($default->getErrorCode(), intl_get_error_code());

// ICU accepts the syntax and reports the precision limit when exporting.
$formatter = IntlNumberFormatter::createFromSkeleton(str_repeat('@', 1000), 'en_US');
var_dump($formatter->toSkeleton());
var_dump(intl_error_name($formatter->getErrorCode()));
?>
--EXPECT--
bool(true)
bool(true)
bool(false)
string(0) ""
int(0)
int(0)
bool(false)
string(30) "U_NUMBER_ARG_OUTOFBOUNDS_ERROR"
