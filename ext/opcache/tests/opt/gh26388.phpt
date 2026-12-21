--TEST--
GH-26388 (diagnostics dropped with an unused result)
--CREDITS--
Jiang Yuancheng
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.optimization_level=-1
--FILE--
<?php
function cast_string(float $a) { $r = (string) $a; }
function cast_array(float $a) { $r = (array) $a; }
function concat(float $a) { $r = $a . 'x'; }
function power(int $a, int $b) { $r = $a ** $b; }

cast_string(NAN);
cast_array(NAN);
concat(NAN);
power(0, -1);
?>
--EXPECTF--
Warning: unexpected NAN value was coerced to string in %s on line %d

Warning: unexpected NAN value was coerced to array in %s on line %d

Warning: unexpected NAN value was coerced to string in %s on line %d

Deprecated: Power of base 0 and negative exponent is deprecated in %s on line %d
