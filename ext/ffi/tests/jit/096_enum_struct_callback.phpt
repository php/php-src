--TEST--
FFI/JIT: struct-by-value callback with an enum field (GH-25558)
--DESCRIPTION--
libffi used to describe an enum struct field as void, so the following
char was read as 0. Keep the layout correct when tracing JIT compiles
the closure body and the call through a function pointer.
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
        typedef enum {
            RED = 0,
            GREEN = 1
        } color;

        typedef struct {
            char a;
            color b;
            char c;
        } test;

        typedef struct {
            int (*read_b)(test x);
            char (*read_c)(test x);
        } functions;
    EOF);

    $functions = $ffi->new('functions');
    $functions->read_b = fn ($x) => $x->b;
    $functions->read_c = fn ($x) => $x->c;

    $s = $ffi->new('test');
    $s->a = 2;
    $s->b = $ffi->GREEN;
    $s->c = 3;

    $b = $c = 0;
    for ($i = 0; $i < 5; $i++) {
        $b = ($functions->read_b)($s);
        $c = (int)($functions->read_c)($s);
    }
    var_dump($b, $c);
}
test();
?>
--EXPECT--
int(1)
int(3)
