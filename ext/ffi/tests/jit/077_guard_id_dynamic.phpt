--TEST--
FFI/JIT 077: distinct char[N] types take stable ids in opcache SHM, not the JIT buffer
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
opcache.jit=tracing
opcache.jit_buffer_size=32M
opcache.jit_hot_loop=255
opcache.jit_hot_func=0
opcache.jit_hot_return=0
opcache.jit_hot_side_exit=0
--FILE--
<?php
$before = opcache_get_status(false);
$buffer = $before['jit']['buffer_free'];
$used = $before['memory_usage']['used_memory'];

$ffi = FFI::cdef();
$byte = function ($value) {
    $got = $value[0];
    return is_string($got) ? ord($got) : $got;
};
$ids = [];
for ($n = 1; $n <= 32; $n++) {
    $value = $ffi->new("char[$n]");
    $value[0] = chr($n);
    $ids[$n] = zend_test_ffi_guard_id($value);
    if ($byte($value) !== $n) {
        echo "char[$n] lost its value\n";
        return;
    }
}
for ($n = 1; $n <= 32; $n++) {
    $value = $ffi->new("char[$n]");
    if (zend_test_ffi_guard_id($value) !== $ids[$n]) {
        echo "char[$n] id changed\n";
        return;
    }
}
$unique = array_unique($ids);
if (count($unique) !== 32 || min($ids) < 0x10000) {
    echo "dynamic lengths did not receive distinct ids\n";
    return;
}

$after = opcache_get_status(false);
if ($after['jit']['buffer_free'] !== $buffer) {
    echo "type cache consumed the JIT buffer\n";
    return;
}
/* --repeat reuses SHM types from the previous run, so used_memory may not grow. */
if ($after['memory_usage']['used_memory'] < $used) {
    echo "opcache SHM shrank unexpectedly\n";
    return;
}
echo "ok\n";
?>
--EXPECT--
ok
