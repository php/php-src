--TEST--
FFI/JIT: FFI::new() CData stays compatible with pointer fields from the same cdef
--DESCRIPTION--
Regression: skipping SHM persist for cdef scopes while still interning FFI::new()
types produced two struct objects with the same C name. Assignment then failed
with "Incompatible types ... 'struct Node*' from type 'struct Node*'".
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
        typedef struct Node {
            struct Node *next;
            int v;
        } Node;
    ");
    $root = $ffi->new("Node");
    $root->v = 1;
    $owned = [];
    for ($i = 0; $i < 5; $i++) {
        $n = $ffi->new("Node", false);
        $owned[] = $n;
        $n->v = $i + 2;
        $n->next = FFI::addr($root);
        $root->next = $n;
    }
    var_dump($root->next->v, $root->next->next->v);
    foreach ($owned as $n) {
        FFI::free($n);
    }
}
test();
?>
--EXPECT--
int(6)
int(1)
