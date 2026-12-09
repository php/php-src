--TEST--
FFI/JIT 078: same typedef name in different cdef texts keeps distinct ids
--EXTENSIONS--
ffi
opcache
zend_test
--INI--
ffi.enable=1
opcache.enable=1
opcache.enable_cli=1
opcache.protect_memory=1
opcache.file_cache_only=0
;opcache.jit=tracing
opcache.jit_buffer_size=32M
opcache.jit_hot_loop=1
opcache.jit_hot_func=0
opcache.jit_hot_return=0
opcache.jit_hot_side_exit=0
--FILE--
<?php
function sum_a($s) {
    $n = 0;
    for ($i = 0; $i < 5; $i++) {
        $n += $s->a;
    }
    return $n;
}

$ab_code = "typedef struct { int32_t a; int32_t b; } S;";
$ba_code = "typedef struct { int32_t b; int32_t a; } S;";
$ab = FFI::cdef($ab_code)->new("S");
$ab->a = 2;
$ab->b = 20;
$ba = FFI::cdef($ba_code)->new("S");
$ba->a = 3;
$ba->b = 30;

$id_ab = zend_test_ffi_guard_id($ab);
$id_ba = zend_test_ffi_guard_id($ba);
$id_ab_again = zend_test_ffi_guard_id(FFI::cdef($ab_code)->new("S"));

if ($id_ab < 0x10000 || $id_ba < 0x10000 || $id_ab === $id_ba) {
    echo "layouts were not distinguished\n";
    return;
}
if ($id_ab_again !== $id_ab) {
    echo "same definition did not reuse the SHM type\n";
    return;
}

var_dump(sum_a($ab));
var_dump(sum_a($ba));
?>
--EXPECT--
int(10)
int(15)
