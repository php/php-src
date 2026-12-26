--TEST--
GH-26388 (diagnostics dropped with an unused result)
--CREDITS--
Jiang Yuancheng
--EXTENSIONS--
opcache
--FILE--
<?php
function cast_string(float $a) { $r = (string) $a; }
function cast_array(float $a) { $r = (array) $a; }
function concat(float $a) { $r = $a . 'x'; }
function bool_xor(float $a) { $r = ($a xor true); }
function power(int $a, int $b) { $r = $a ** $b; }

cast_string(NAN);
cast_array(NAN);
concat(NAN);
bool_xor(NAN);
power(0, -1);
?>
--EXPECTF--
Warning: unexpected NAN value was coerced to string in %s on line %d

Warning: unexpected NAN value was coerced to array in %s on line %d

Warning: unexpected NAN value was coerced to string in %s on line %d

Warning: unexpected NAN value was coerced to bool in %s on line %d

Deprecated: Power of base 0 and negative exponent is deprecated in %s on line %d
