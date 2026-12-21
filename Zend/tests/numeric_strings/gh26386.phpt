--TEST--
GH-26386: Numeric string with max-length digits followed by dangling exponent sign
--FILE--
<?php

if (PHP_INT_SIZE === 8) {
    $maxPlus1 = '9223372036854775808';
    $minMinus1 = '-9223372036854775809';
    $fits = '1999999999999999999';
} else {
    $maxPlus1 = '2147483648';
    $minMinus1 = '-2147483649';
    $fits = '1999999999';
}
$min = "-{$maxPlus1}";

foreach (['e+', 'e-', 'E+', 'E-'] as $suffix) {
    var_dump(@("{$maxPlus1}{$suffix}" + 0) === (float) $maxPlus1);
    var_dump(@("{$minMinus1}{$suffix}" + 0) === (float) $minMinus1);
    var_dump(@("{$fits}{$suffix}" + 0) === (int) $fits);
    var_dump((int) "{$maxPlus1}{$suffix}" === PHP_INT_MAX);
    var_dump((int) "{$minMinus1}{$suffix}" === PHP_INT_MIN);
}

var_dump(@("00{$maxPlus1}e+" + 0) === (float) $maxPlus1);
var_dump(@("{$maxPlus1}e+ " + 0) === (float) $maxPlus1);
var_dump(@("{$maxPlus1}e+x" + 0) === (float) $maxPlus1);

foreach (['e+', 'e-', 'E+', 'E-', 'e', 'x', ' '] as $suffix) {
    var_dump(@("{$min}{$suffix}" + 0) === PHP_INT_MIN);
}

var_dump(("{$min} " + 0) === PHP_INT_MIN);
var_dump((" {$min} " + 0) === PHP_INT_MIN);
var_dump(("-00{$maxPlus1} " + 0) === PHP_INT_MIN);
var_dump(("+{$maxPlus1} " + 0) === (float) $maxPlus1);

var_dump(is_numeric('123e+4'));
var_dump(is_numeric('123e-4'));
var_dump(is_numeric('123e4'));
var_dump(is_numeric('1.5e+2'));
var_dump(is_numeric("{$min} "));
var_dump(is_numeric('123e+'));
var_dump(is_numeric('123e-'));
var_dump(is_numeric("{$maxPlus1}e+"));
var_dump(is_numeric("{$fits}e+"));
var_dump(is_numeric("{$min}e+"));
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(false)
bool(false)
bool(false)
bool(false)
bool(false)
