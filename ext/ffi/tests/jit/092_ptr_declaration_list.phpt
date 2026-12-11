--TEST--
FFI/JIT: mixed pointer declarators in a struct field list
--DESCRIPTION--
Regression: tracing JIT specialized FFI::addr() of an owned pointer and
FETCH_DIM of uint8_t** / uint8_t* fields from `uint8_t** a, *b, c`, then
aborted (debug) or segfaulted (ARM) when the addr() type was not in the
trace. Keep compiling addr() from the CData object and index the fields.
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
    $ffi = FFI::cdef(<<<EOF
        struct MyStruct {
            uint8_t** a, *b, c;
        };
    EOF);
    $out = null;
    for ($i = 0; $i < 5; $i++) {
        $test_struct = $ffi->new('struct MyStruct');
        $one = $ffi->new("uint8_t");
        $one->cdata = 1;
        $oneptr = FFI::addr($one);
        $oneptrptr = FFI::addr($oneptr);
        $test_struct->a = $oneptrptr;
        $test_struct->b = $oneptr;
        $test_struct->c = $one;
        $out = [
            $test_struct->a[0][0],
            $test_struct->b[0],
            $test_struct->c,
        ];
    }
    var_dump($out[0], $out[1], $out[2]);
}
test();
?>
--EXPECT--
int(1)
int(1)
int(1)
