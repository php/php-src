--TEST--
JIT: Incorrect TSSA type inference after FE_FETCH with identical branches
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.jit=tracing
opcache.jit_buffer_size=16M
--FILE--
<?php

function first(array $a) {
    foreach ($a as $v) { break; }
    return $v;
}

for ($i = 0; $i < 4; $i++) {
    var_dump(first([$i, 2, 3]));
}

?>
--EXPECT--
int(0)
int(1)
int(2)
int(3)
