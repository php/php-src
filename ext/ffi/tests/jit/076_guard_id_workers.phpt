--TEST--
FFI/JIT 076: workers sharing one SHM keep a single id per definition
--EXTENSIONS--
ffi
opcache
zend_test
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip not for Windows');
?>
--INI--
ffi.enable=1
opcache.enable=1
opcache.enable_cli=1
opcache.protect_memory=1
opcache.file_cache_only=0
opcache.jit_buffer_size=32M
--FILE--
<?php
$race = "typedef struct { int32_t a; int32_t b; } race_shared;";
$type_a = "typedef struct { int32_t a; int32_t b; } race_a;";
$type_b = "typedef struct { int32_t b; int32_t a; } race_b;";
$dir = __DIR__;
$go = $dir . "/076_go.tmp";
$ready_a = $dir . "/076_ready_a.tmp";
$ready_b = $dir . "/076_ready_b.tmp";
$out_a = $dir . "/076_a.tmp";
$out_b = $dir . "/076_b.tmp";
foreach ([$go, $ready_a, $ready_b, $out_a, $out_b] as $path) {
    @unlink($path);
}

$libc = FFI::cdef("int fork(void); int waitpid(int pid, int *status, int options); void _exit(int status);");
$status_a = $libc->new("int");
$status_b = $libc->new("int");
flush();
$pid_a = $libc->fork();
if ($pid_a < 0) {
    echo "fork failed\n";
    return;
}
if ($pid_a === 0) {
    file_put_contents($ready_a, "1");
    while (!file_exists($go)) {
        usleep(1000);
    }
    $shared = FFI::cdef($race)->new("race_shared");
    $own = FFI::cdef($type_a)->new("race_a");
    file_put_contents($out_a, zend_test_ffi_guard_id($shared) . "\n" . zend_test_ffi_guard_id($own));
    $libc->_exit(0);
}
$pid_b = $libc->fork();
if ($pid_b < 0) {
    echo "fork failed\n";
    $libc->waitpid($pid_a, FFI::addr($status_a), 0);
    return;
}
if ($pid_b === 0) {
    file_put_contents($ready_b, "1");
    while (!file_exists($go)) {
        usleep(1000);
    }
    $shared = FFI::cdef($race)->new("race_shared");
    $own = FFI::cdef($type_b)->new("race_b");
    file_put_contents($out_b, zend_test_ffi_guard_id($shared) . "\n" . zend_test_ffi_guard_id($own));
    $libc->_exit(0);
}

$deadline = microtime(true) + 5;
while ((!file_exists($ready_a) || !file_exists($ready_b)) && microtime(true) < $deadline) {
    usleep(1000);
}
file_put_contents($go, "1");
$libc->waitpid($pid_a, FFI::addr($status_a), 0);
$libc->waitpid($pid_b, FFI::addr($status_b), 0);

$ok = (($status_a->cdata & 0x7f) === 0) && ((($status_a->cdata >> 8) & 0xff) === 0)
    && (($status_b->cdata & 0x7f) === 0) && ((($status_b->cdata >> 8) & 0xff) === 0);
if (!$ok || !is_file($out_a) || !is_file($out_b)) {
    echo "worker failed\n";
} else {
    [$race_a, $id_a] = array_map('intval', file($out_a, FILE_IGNORE_NEW_LINES));
    [$race_b, $id_b] = array_map('intval', file($out_b, FILE_IGNORE_NEW_LINES));
    $again = zend_test_ffi_guard_id(FFI::cdef($race)->new("race_shared"));
    if ($race_a < 0x10000 || $race_a !== $race_b || $race_a !== $again) {
        echo "shared definition did not keep one id\n";
    } elseif ($id_a < 0x10000 || $id_b < 0x10000 || $id_a === $id_b || $id_a === $race_a || $id_b === $race_a) {
        echo "worker-local types collided\n";
    } else {
        echo "ok\n";
    }
}
foreach ([$go, $ready_a, $ready_b, $out_a, $out_b] as $path) {
    @unlink($path);
}
?>
--EXPECT--
ok
