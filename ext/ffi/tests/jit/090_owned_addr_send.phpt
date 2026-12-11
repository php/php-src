--TEST--
FFI/JIT: FFI::addr() in a hot loop does not crash tracing JIT or fail type checks
--DESCRIPTION--
Regression: owned pointer types from FFI::addr() were dropped from traces to
avoid use-after-free, then zend_jit_ffi_send_val asserted op1_ffi_type != NULL
and the interpreter rejected the pointer as incompatible with the same C type.
Unused FFI::addr()/typeof() results have no SSA result_def and must not abort.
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
    $ffi = FFI::cdef("
        typedef struct { int x; } S;
    ");
    $a = $ffi->new("S");
    $a->x = 9;
    $p = null;
    for ($i = 0; $i < 5; $i++) {
        $p = FFI::addr($a);
        $p->x = $i;
        FFI::addr($a);
        FFI::typeof($a);
        FFI::sizeof($a);
        FFI::isNull($p);
    }
    var_dump($a->x, $p->x, FFI::isNull($p));
}
test();
?>
--EXPECT--
int(4)
int(4)
bool(false)
