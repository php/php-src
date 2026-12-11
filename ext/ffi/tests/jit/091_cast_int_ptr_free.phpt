--TEST--
FFI/JIT: cast of a PHP int to a pointer, then FFI::free(), in a hot loop
--DESCRIPTION--
Regression: tracing JIT specialized FFI::cast() / FFI::free() and then hit
ZEND_UNREACHABLE in zend_jit_ffi_send_val when the source was a PHP integer
(or an unrecorded owned type) instead of a persistent CData type.
--EXTENSIONS--
ffi
opcache
--SKIPIF--
<?php
if (substr(PHP_OS, 0, 3) == 'WIN') die("skip no malloc() on windows");
?>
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
    $ffi = FFI::cdef("void *malloc(size_t size);");
    for ($i = 0; $i < 5; $i++) {
        $ptr = $ffi->malloc(16);
        $addr = $ffi->cast("uintptr_t", $ffi->cast("char*", $ptr))->cdata;
        $p = FFI::cdef()->cast("char*", $addr);
        FFI::free($p);
    }
    echo "ok\n";
}
test();
?>
--EXPECT--
ok
