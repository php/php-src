--TEST--
JIT SPACESHIP: the left operand calls a function that never returns
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=function
--EXTENSIONS--
opcache
--FILE--
<?php
function nev(): never {
    throw new Exception("never");
}

function f() {
    return nev() <=> 1;
}

try {
    f();
} catch (Exception $e) {
    echo $e->getMessage(), "\n";
}
?>
--EXPECT--
never
