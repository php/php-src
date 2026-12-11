--TEST--
FFI/JIT: tracing JIT reads a struct field and scalar cdata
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
    $a = FFI::cdef()->new("struct {int32_t a; int32_t b;}");
    $a->a = 12;
    $n = FFI::cdef()->new("int");
    $n->cdata = 42;
    $sum = 0;
    $scaled = 0;
    for ($i = 0; $i < 5; $i++) {
        $sum += $a->a;
        $scaled += $n->cdata;
    }
    var_dump($sum, $scaled);
}
test();
?>
--EXPECT--
int(60)
int(210)
