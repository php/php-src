--TEST--
JIT: IR folding of c1 - (c2 - x)
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit_buffer_size=64M
opcache.jit=function
--EXTENSIONS--
opcache
--FILE--
<?php
function positive(int $x): int { $s = $x & 7; return 32 - (8 - $s); }
function negative(int $x): int { $s = $x & 7; return 8 - (32 - $s); }
function zero(int $x): int { $s = $x & 7; return 8 - (8 - $s); }

var_dump(positive(1), negative(1), zero(1));
?>
--EXPECT--
int(25)
int(-23)
int(1)
