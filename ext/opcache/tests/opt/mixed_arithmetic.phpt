--TEST--
MUL specialization must account for operand swapping after constant propagation
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.optimization_level=-1
opcache.jit=disable
--FILE--
<?php

function mul(int $i) {
    $factor = 1.5;
    return $factor * $i;
}

var_dump(mul(7));
?>
--EXPECT--
float(10.5)
