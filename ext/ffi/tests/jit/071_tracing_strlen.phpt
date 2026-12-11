--TEST--
FFI/JIT: tracing JIT calls strlen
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
--SKIPIF--
<?php
try {
    FFI::cdef("size_t strlen(const char *s);", "libc.so.6");
} catch (Throwable $_) {
    die("skip libc.so.6 not available");
}
?>
--FILE--
<?php
function test() {
    $ffi = FFI::cdef("size_t strlen(const char *s);", "libc.so.6");
    $n = 0;
    for ($i = 0; $i < 5; $i++) {
        $n += $ffi->strlen("abcd");
    }
    var_dump($n);
}
test();
?>
--EXPECT--
int(20)
