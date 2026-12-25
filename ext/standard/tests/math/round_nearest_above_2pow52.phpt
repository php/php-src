--TEST--
round() to nearest and number_format() when value * 10^places is above 2^52
--FILE--
<?php
var_dump(round(455714482866859.75, 1));
var_dump(round(-455714482866859.75, 1));
var_dump(round(455714482866859.75, 1, RoundingMode::HalfEven));
var_dump(round(455714482866859.75, 1, RoundingMode::TowardsZero));
var_dump(number_format(59524.82623291015625, 11));
?>
--EXPECT--
float(455714482866859.8)
float(-455714482866859.8)
float(455714482866859.8)
float(455714482866859.7)
string(18) "59,524.82623291016"
