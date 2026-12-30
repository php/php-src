--TEST--
NumberFormatter attributes and symbols above the 32-bit range are not truncated
--EXTENSIONS--
intl
--SKIPIF--
<?php if (PHP_INT_SIZE != 8) die('skip 64-bit only'); ?>
--FILE--
<?php
$f = new NumberFormatter('en_US', NumberFormatter::DECIMAL);
$attr = NumberFormatter::POSITIVE_PREFIX + (1 << 32);

var_dump($f->setTextAttribute($attr, 'X'));
echo $f->getErrorMessage(), PHP_EOL;
var_dump($f->format(42));
var_dump($f->getTextAttribute($attr));
echo $f->getErrorMessage(), PHP_EOL;

$f = new NumberFormatter('en_US', NumberFormatter::SPELLOUT);
$attr = NumberFormatter::DEFAULT_RULESET + (1 << 32);

var_dump($f->setTextAttribute($attr, '%spellout-ordinal'));
echo $f->getErrorMessage(), PHP_EOL;
var_dump($f->format(3));
var_dump($f->getTextAttribute($attr));
echo $f->getErrorMessage(), PHP_EOL;

$f = new NumberFormatter('en_US', NumberFormatter::DECIMAL);
$attr = NumberFormatter::MAX_FRACTION_DIGITS + (1 << 32);

var_dump($f->setAttribute($attr, 1));
echo $f->getErrorMessage(), PHP_EOL;
var_dump($f->format(1.25));
var_dump($f->getAttribute($attr));
echo $f->getErrorMessage(), PHP_EOL;

$symbol = NumberFormatter::DECIMAL_SEPARATOR_SYMBOL + (1 << 32);

var_dump($f->setSymbol($symbol, ';'));
echo intl_get_error_message(), PHP_EOL;
var_dump($f->format(1.25));
var_dump($f->getSymbol($symbol));
echo intl_get_error_message(), PHP_EOL;
?>
--EXPECT--
bool(false)
NumberFormatter::setTextAttribute(): Error setting text attribute: U_UNSUPPORTED_ERROR
string(2) "42"
bool(false)
NumberFormatter::getTextAttribute(): Error getting attribute value: U_UNSUPPORTED_ERROR
bool(false)
NumberFormatter::setTextAttribute(): Error setting text attribute: U_UNSUPPORTED_ERROR
string(5) "three"
bool(false)
NumberFormatter::getTextAttribute(): Error getting attribute value: U_UNSUPPORTED_ERROR
bool(false)
NumberFormatter::setAttribute(): Error setting attribute value: U_UNSUPPORTED_ERROR
string(4) "1.25"
bool(false)
NumberFormatter::getAttribute(): Error getting attribute value: U_UNSUPPORTED_ERROR
bool(false)
NumberFormatter::setSymbol(): invalid symbol value: U_ILLEGAL_ARGUMENT_ERROR
string(4) "1.25"
bool(false)
NumberFormatter::getSymbol(): invalid symbol value: U_ILLEGAL_ARGUMENT_ERROR
