--TEST--
FFI/JIT: circular list built with FFI::addr(new(..., false))
--DESCRIPTION--
Regression: list.phpt aborted in zend_jit_ffi_send_val because every node
pointer is an owned FFI::addr() type omitted from the trace. Field access
and pointer comparison must keep working under tracing JIT.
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
        typedef struct _dlist dlist;
        struct _dlist {
            int data;
            dlist *prev;
            dlist *next;
        };
    ");
    $nodes = [];
    $root = FFI::addr($ffi->new("dlist", false));
    $nodes[] = $root;
    $root->data = 0;
    $root->next = $root;
    $root->prev = $root;
    for ($i = 1; $i <= 5; $i++) {
        $node = FFI::addr($ffi->new("dlist", false));
        $nodes[] = $node;
        $node->data = $i;
        $node->next = $root;
        $node->prev = $root->prev;
        $root->prev->next = $node;
        $root->prev = $node;
    }
    $sum = 0;
    $n = $root->next;
    while ($n != $root) {
        $sum += $n->data;
        $n = $n->next;
    }
    var_dump($sum);
    foreach ($nodes as $node) {
        FFI::free($node);
    }
}
test();
?>
--EXPECT--
int(15)
