--TEST--
JIT SPACESHIP: floating-point comparisons with NaN and signed zero
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=tracing
opcache.jit_hot_func=2
--EXTENSIONS--
opcache
--FILE--
<?php
function cmp(float $a, float $b): int {
    return $a <=> $b;
}

// Warm up cmp() before checking the compiled comparisons.
cmp(0.0, 0.0);
cmp(1.0, 2.0);

var_dump(cmp(1.5, 2.5));
var_dump(cmp(2.5, 1.5));
var_dump(cmp(-0.0, 0.0));
var_dump(cmp(INF, INF));
var_dump(cmp(NAN, 1.0));
var_dump(cmp(1.0, NAN));
?>
--EXPECT--
int(-1)
int(1)
int(0)
int(0)
int(1)
int(1)
