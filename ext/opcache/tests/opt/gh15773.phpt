--TEST--
GH-15773: Negated comparisons keep their meaning when the operands are unordered (NAN, incomparable arrays)
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.optimization_level=-1
opcache.file_update_protection=0
--EXTENSIONS--
opcache
--FILE--
<?php
function not_greater($a, $b) { return !($a > $b); }
function not_smaller($a, $b) { return !($a < $b); }
function not_greater_or_equal($a, $b) { return !($a >= $b); }
function not_smaller_or_equal($a, $b) { return !($a <= $b); }

$nan = sqrt(-1);
$one = 0.0 + $argc;
var_dump(not_greater($nan, $one), not_smaller($nan, $one), not_greater_or_equal($nan, $one), not_smaller_or_equal($nan, $one));

$a = ['x' => 1];
$b = ['y' => $argc];
var_dump(not_greater($a, $b), not_smaller($a, $b));
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
