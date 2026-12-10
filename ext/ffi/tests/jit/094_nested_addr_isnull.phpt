--TEST--
FFI/JIT: nested FFI::addr() plus isNull() does not abort tracing JIT
--DESCRIPTION--
Regression: FFI::addr($ptr) where $ptr is itself an owned pointer left
op1_ffi_type NULL. isNull() of that result must fall back instead of
asserting, and the pointer must still compare as non-NULL.
--EXTENSIONS--
ffi
opcache
--INI--
ffi.enable=1
opcache.enable=1
opcache.enable_cli=1
opcache.jit=tracing
opcache.jit_buffer_size=32M
opcache.jit_hot_loop=1
opcache.jit_hot_func=0
opcache.jit_hot_return=0
opcache.jit_hot_side_exit=0
--FILE--
<?php
function test() {
    $ffi = FFI::cdef("typedef struct { uint8_t v; } S;");
    $a = $ffi->new("S");
    $a->v = 7;
    $nulls = $vals = null;
    for ($i = 0; $i < 5; $i++) {
        $p = FFI::addr($a);
        $pp = FFI::addr($p);
        $nulls = [FFI::isNull($p), FFI::isNull($pp)];
        $vals = [$p->v, $pp[0]->v];
    }
    var_dump($nulls[0], $nulls[1], $vals[0], $vals[1]);
}
test();
?>
--EXPECT--
bool(false)
bool(false)
int(7)
int(7)
