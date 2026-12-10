--TEST--
FFI/JIT: sizeof/typeof/alignof of an owned FFI::addr() pointer
--DESCRIPTION--
Regression: owned types from FFI::addr() are omitted from traces. sizeof and
typeof must still compile by loading cdata->type at run time and clearing the
OWNED tag; otherwise debug builds abort and ARM can SIGSEGV on a misaligned load.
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
    $ffi = FFI::cdef("struct S { int x; };");
    $a = $ffi->new("struct S");
    $sz = $al = $kind = null;
    for ($i = 0; $i < 5; $i++) {
        $p = FFI::addr($a);
        $sz = FFI::sizeof($p);
        $al = FFI::alignof($p);
        $kind = FFI::typeof($p)->getKind();
    }
    var_dump($sz === PHP_INT_SIZE, $al === PHP_INT_SIZE, $kind === FFI\CType::TYPE_POINTER);
}
test();
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
