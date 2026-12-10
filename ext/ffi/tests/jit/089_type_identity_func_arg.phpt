--TEST--
FFI/JIT: FFI::new() struct is a compatible argument of a C function from the same cdef
--DESCRIPTION--
Regression: interned SHM copies of FFI::new() types did not match the function
signature types when the cdef scope was not persisted (it had FUNC symbols).
Error was "expecting 'struct ...', found 'struct ...'" with identical names.
--EXTENSIONS--
ffi
opcache
zend_test
--SKIPIF--
<?php
if (PHP_OS_FAMILY == 'Windows' && ((1 << 31) > 0)) die('xfail libffi doesn\'t properly support passing big structures by value on Windows/64');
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
    $ffi = FFI::cdef(<<<HEADER
        typedef struct bug80847_01 {
            uint64_t b;
            double c;
        } bug80847_01;
        typedef struct bug80847_02 {
            bug80847_01 a;
        } bug80847_02;
        bug80847_02 ffi_bug80847(bug80847_02 s);
    HEADER);
    $y = null;
    for ($i = 0; $i < 5; $i++) {
        $x = $ffi->new('bug80847_02');
        $x->a->b = 42;
        $x->a->c = 42.5;
        $y = $ffi->ffi_bug80847($x);
    }
    var_dump($y->a->b, $y->a->c);
}
test();
?>
--EXPECT--
int(52)
float(32.5)
