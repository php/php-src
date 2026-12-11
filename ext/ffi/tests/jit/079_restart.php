<?php
function sum_a($s) {
    $n = 0;
    for ($i = 0; $i < 5; $i++) {
        $n += $s->a;
    }
    return $n;
}

$state = __DIR__ . "/079_state.tmp";
$preloaded = FFI::scope("JIT_RESTART")->new("jit_restart_ab");
$preload_id = zend_test_ffi_guard_id($preloaded);

$code = "typedef struct { int32_t a; int32_t b; } restart_ab;";
$cached = FFI::cdef($code)->new("restart_ab");
$cached_id = zend_test_ffi_guard_id($cached);
$cached->a = 2;
$cached->b = 20;

if (!is_file($state)) {
    file_put_contents($state, $preload_id . "\n" . $cached_id);
    echo "first\n";
    var_dump(sum_a($cached));
    $swapped = FFI::cdef("typedef struct { int32_t b; int32_t a; } restart_ba;")->new("restart_ba");
    $swapped->a = 3;
    $swapped->b = 30;
    var_dump(sum_a($swapped));
    var_dump(opcache_reset());
    return;
}

[$old_preload, $old_cached] = array_map("intval", file($state, FILE_IGNORE_NEW_LINES));
echo $preload_id === $old_preload ? "preload-stable\n" : "preload-changed\n";
echo $cached_id !== $old_cached ? "cached-new\n" : "cached-reused\n";
var_dump(sum_a($cached));
$swapped = FFI::cdef("typedef struct { int32_t b; int32_t a; } restart_ba;")->new("restart_ba");
$swapped->a = 3;
$swapped->b = 30;
var_dump(sum_a($swapped));
