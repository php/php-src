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

class C {
    public int $prop = 0;
}

function test() {
    foreach ([new C()] as $c) {
        break;
    }

    echo $c->prop, "\n";
}

test();
test();

?>
--EXPECT--
0
0
