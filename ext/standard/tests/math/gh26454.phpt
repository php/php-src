--TEST--
GH-26454: round() in a directed mode must not go past the value
--FILE--
<?php
var_dump(round(0.09999999999999999, 2, RoundingMode::TowardsZero));
var_dump(round(899.0999999999999, 1, RoundingMode::TowardsZero));
var_dump(round(-899.0999999999999, 1, RoundingMode::TowardsZero));
var_dump(round(899.0999999999999, 1, RoundingMode::NegativeInfinity));
var_dump(round(-899.0999999999999, 1, RoundingMode::PositiveInfinity));

// Other modes are not affected
var_dump(round(899.0999999999999, 1, RoundingMode::AwayFromZero));
var_dump(round(899.0999999999999, 1, RoundingMode::HalfAwayFromZero));
?>
--EXPECT--
float(0.09)
float(899)
float(-899)
float(899)
float(-899)
float(899.1)
float(899.1)
